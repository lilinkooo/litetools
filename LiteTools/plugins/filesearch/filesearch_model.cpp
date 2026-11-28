#include "filesearch_model.h"

#include "filesearch_format.h"

#include <QDir>
#include <QFileInfo>

FileSearchResultModel::FileSearchResultModel(QObject* parent)
    : QAbstractTableModel(parent)
{
}

int FileSearchResultModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_hits.size();
}

int FileSearchResultModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant FileSearchResultModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_hits.size()) {
        return QVariant();
    }

    const FileSearchHit& hit = m_hits.at(index.row());

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case NameColumn:
            return hit.name;
        case TypeColumn:
            return filesearch_format::typeText(QFileInfo(hit.name).suffix(), hit.isDir);
        case SizeColumn:
            return hit.isDir ? QStringLiteral("—")
                             : filesearch_format::sizeText(hit.size);
        case ModifiedColumn:
            return filesearch_format::timeText(hit.modifiedAt);
        case PathColumn:
            return hit.isDir ? hit.path : QFileInfo(hit.path).absolutePath();
        default:
            break;
        }
        return QVariant();

    case Qt::ToolTipRole:
        return hit.path;

    case Qt::TextAlignmentRole:
        if (index.column() == SizeColumn) {
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        }
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);

    case Qt::DecorationRole:
        // 暂不使用图标：图标服务尚未实现，留空比放问号图标更干净
        return QVariant();

    default:
        break;
    }

    return QVariant();
}

QVariant FileSearchResultModel::headerData(int section,
                                           Qt::Orientation orientation,
                                           int role) const
{
    if (role != Qt::DisplayRole) {
        return QVariant();
    }

    if (orientation == Qt::Vertical) {
        return section + 1;
    }

    switch (section) {
    case NameColumn:     return QStringLiteral("名称");
    case TypeColumn:     return QStringLiteral("类型");
    case SizeColumn:     return QStringLiteral("大小");
    case ModifiedColumn: return QStringLiteral("修改时间");
    case PathColumn:     return QStringLiteral("所在位置");
    default:             break;
    }
    return QVariant();
}

void FileSearchResultModel::clearResults()
{
    if (m_hits.isEmpty()) {
        return;
    }

    beginResetModel();
    m_hits.clear();
    endResetModel();
}

void FileSearchResultModel::appendHits(const QList<FileSearchHit>& hits)
{
    if (hits.isEmpty()) {
        return;
    }

    const int first = m_hits.size();
    const int last = first + hits.size() - 1;

    beginInsertRows(QModelIndex(), first, last);
    m_hits.append(hits);
    endInsertRows();
}

const FileSearchHit* FileSearchResultModel::hitAt(int row) const
{
    if (row < 0 || row >= m_hits.size()) {
        return nullptr;
    }
    return &m_hits.at(row);
}
