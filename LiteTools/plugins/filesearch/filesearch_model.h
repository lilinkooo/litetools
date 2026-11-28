#ifndef LITETOOLS_FILESEARCH_MODEL_H
#define LITETOOLS_FILESEARCH_MODEL_H

#include <QAbstractTableModel>
#include <QList>

#include "filesearch_types.h"

/*!
    \brief 检索结果表模型。

    用 QAbstractTableModel + QTableView 而不是 QTableWidget：
    结果可能达到数千行，逐条创建 QTableWidgetItem 的内存与刷新代价都更高。
    这里只保存值类型，批量插入时用 beginInsertRows 一次性通知视图。
*/
class FileSearchResultModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        NameColumn = 0,
        TypeColumn,
        SizeColumn,
        ModifiedColumn,
        PathColumn,
        ColumnCount
    };

    explicit FileSearchResultModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section,
                        Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

    void clearResults();
    void appendHits(const QList<FileSearchHit>& hits);

    //! 行号越界时返回 nullptr
    const FileSearchHit* hitAt(int row) const;

private:
    QList<FileSearchHit> m_hits;
};

#endif // LITETOOLS_FILESEARCH_MODEL_H
