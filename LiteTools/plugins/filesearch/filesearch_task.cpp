#include "filesearch_task.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QRegularExpression>

namespace {

constexpr int kBatchSize = 128;
constexpr qint64 kProgressIntervalMs = 120;

//! 结果推送的时间阈值：即使没攒够 kBatchSize 也要把已有命中送出去
constexpr qint64 kBatchFlushIntervalMs = 120;

/*!
    \brief 文件名匹配。

    规则对齐 Everything 的使用直觉：

      · 关键字为空        -> 全部匹配（配合类型/扩展名做浏览式列举）；
      · 含 * 或 ?         -> 按通配符整名匹配；
      · 其它情况          -> 按子串包含（不区分大小写，除非用户勾选）。
*/
class NameMatcher
{
public:
    NameMatcher(const QString& keyword, bool caseSensitive)
        : m_caseSensitive(caseSensitive)
    {
        if (keyword.isEmpty()) {
            m_matchAll = true;
            return;
        }

        const bool wildcard = keyword.contains(QLatin1Char('*'))
                              || keyword.contains(QLatin1Char('?'));
        if (wildcard) {
            m_useRegex = true;
            m_regex.setPattern(
                QRegularExpression::wildcardToRegularExpression(keyword));
            m_regex.setPatternOptions(caseSensitive
                                          ? QRegularExpression::NoPatternOption
                                          : QRegularExpression::CaseInsensitiveOption);
            m_valid = m_regex.isValid();
        } else {
            m_needle = caseSensitive ? keyword : keyword.toLower();
        }
    }

    bool matches(const QString& name) const
    {
        if (m_matchAll) {
            return true;
        }
        if (m_useRegex) {
            return m_valid && m_regex.match(name).hasMatch();
        }
        const QString haystack = m_caseSensitive ? name : name.toLower();
        return haystack.contains(m_needle);
    }

private:
    QString m_needle;
    QRegularExpression m_regex;
    bool m_matchAll = false;
    bool m_useRegex = false;
    bool m_caseSensitive = false;
    bool m_valid = true;
};

QStringList normalizeExtensions(const QStringList& raw)
{
    QStringList result;
    for (const QString& item : raw) {
        QString extension = item.trimmed().toLower();
        while (extension.startsWith(QLatin1Char('.'))) {
            extension.remove(0, 1);
        }
        if (!extension.isEmpty() && !result.contains(extension)) {
            result.append(extension);
        }
    }
    return result;
}

/*!
    \brief 排除规则。

    纯名称（如 `node_modules`）按完整名称匹配；含 `*` / `?` 的按通配符匹配。
    目录命中时整棵子树都不进入——这也是排除 `node_modules` 的意义。
*/
class ExcludeMatcher
{
public:
    explicit ExcludeMatcher(const QStringList& patterns)
    {
        for (const QString& raw : patterns) {
            const QString pattern = raw.trimmed();
            if (pattern.isEmpty()) {
                continue;
            }

            if (pattern.contains(QLatin1Char('*')) || pattern.contains(QLatin1Char('?'))) {
                QRegularExpression regex(
                    QRegularExpression::wildcardToRegularExpression(pattern),
                    QRegularExpression::CaseInsensitiveOption);
                if (regex.isValid()) {
                    m_regexes.append(regex);
                }
            } else {
                m_names.append(pattern.toLower());
            }
        }
    }

    bool isEmpty() const { return m_names.isEmpty() && m_regexes.isEmpty(); }

    bool matches(const QString& name) const
    {
        if (m_names.contains(name.toLower())) {
            return true;
        }
        for (const QRegularExpression& regex : m_regexes) {
            if (regex.match(name).hasMatch()) {
                return true;
            }
        }
        return false;
    }

private:
    QStringList m_names;
    QList<QRegularExpression> m_regexes;
};

} // namespace

FileSearchTask::FileSearchTask(quint64 searchId,
                               const FileSearchQuery& query,
                               QObject* parent)
    : QThread(parent)
    , m_searchId(searchId)
    , m_query(query)
{
}

FileSearchTask::~FileSearchTask()
{
    requestCancel();
    if (isRunning()) {
        wait(3000);
    }
}

void FileSearchTask::run()
{
    QElapsedTimer clock;
    clock.start();

    const NameMatcher matcher(m_query.keyword, m_query.matchCase);
    const ExcludeMatcher excludes(m_query.excludePatterns);
    const QStringList extensions = normalizeExtensions(m_query.extensions);
    const int maxResults = qMax(1, m_query.maxResults);

    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot;
    if (m_query.includeHidden) {
        filters |= QDir::Hidden;
    }

    struct PendingDirectory
    {
        QString path;
        int depth = 0;
    };

    QList<PendingDirectory> stack;
    for (const QString& root : m_query.rootPaths) {
        stack.append({ root, 0 });
    }

    int scanned = 0;
    int matched = 0;
    bool canceled = false;
    bool truncated = false;
    qint64 lastReport = 0;

    QList<FileSearchHit> batch;
    qint64 lastBatchFlush = 0;

    // 两个触发条件取其一：攒够一批，或者距离上次推送已超过阈值。
    // 只按数量攒批会让"大目录里偶尔命中几条"的搜索一直空着列表，
    // 用户以为程序没反应，所以补一个按时间的刷新。
    const auto flushBatch = [this, &batch, &lastBatchFlush, &clock]() {
        if (batch.isEmpty()) {
            return;
        }
        emit batchReady(m_searchId, batch);
        batch.clear();
        lastBatchFlush = clock.elapsed();
    };

    while (!stack.isEmpty() && !canceled && !truncated) {
        if (m_cancel.load()) {
            canceled = true;
            break;
        }

        const PendingDirectory current = stack.takeLast();

        QDirIterator iterator(current.path, filters, QDirIterator::NoIteratorFlags);
        while (iterator.hasNext()) {
            if (m_cancel.load()) {
                canceled = true;
                break;
            }

            iterator.next();
            const QFileInfo info = iterator.fileInfo();

            const bool isDir = info.isDir();
            const bool isLink = info.isSymLink();

            // 链接目录会形成环（Windows 的 junction 尤其常见），既不进入也不列出
            if (isLink && isDir) {
                continue;
            }

            ++scanned;

            // 排除项优先于一切：目录命中就整棵子树跳过，文件命中直接忽略
            if (!excludes.isEmpty() && excludes.matches(info.fileName())) {
                continue;
            }

            if (isDir && !isLink
                && (m_query.maxDepth <= 0 || current.depth + 1 <= m_query.maxDepth)) {
                stack.append({ info.absoluteFilePath(), current.depth + 1 });
            }

            const bool typeMatches = isDir ? m_query.includeDirs : m_query.includeFiles;
            bool hit = typeMatches && matcher.matches(info.fileName());

            if (hit && !isDir && !extensions.isEmpty()) {
                hit = extensions.contains(info.suffix().toLower());
            }

            if (hit) {
                FileSearchHit entry;
                entry.path = info.absoluteFilePath();
                entry.name = info.fileName();
                entry.isDir = isDir;
                entry.size = isDir ? 0 : info.size();
                entry.modifiedAt = info.lastModified().toSecsSinceEpoch();

                batch.append(entry);
                ++matched;

                if (batch.size() >= kBatchSize
                    || clock.elapsed() - lastBatchFlush >= kBatchFlushIntervalMs) {
                    flushBatch();
                }

                if (matched >= maxResults) {
                    truncated = true;
                    break;
                }
            }

            const qint64 elapsed = clock.elapsed();
            if (elapsed - lastReport >= kProgressIntervalMs) {
                lastReport = elapsed;
                emit progressChanged(m_searchId, scanned, matched, elapsed);

                // 命中稀疏时进度在动、列表却是空的；这里顺带把半批送出去
                flushBatch();
            }
        }
    }

    flushBatch();

    const qint64 elapsed = clock.elapsed();
    emit progressChanged(m_searchId, scanned, matched, elapsed);
    emit searchFinished(m_searchId, canceled, truncated, scanned, matched, elapsed);
}
