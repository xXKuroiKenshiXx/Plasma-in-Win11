// listmodel.cpp
#include "listmodel.h"

namespace pw {

VariantListModel::VariantListModel(const QStringList &roles, const QString &keyRole, QObject *parent)
    : QAbstractListModel(parent)
    , m_roles(roles)
    , m_key(keyRole)
{
}

int VariantListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant VariantListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const int i = role - Qt::UserRole - 1;
    if (role == Qt::DisplayRole)
        return m_rows[index.row()].value(m_roles.value(0));
    if (i < 0 || i >= m_roles.size())
        return {};
    return m_rows[index.row()].value(m_roles[i]);
}

QHash<int, QByteArray> VariantListModel::roleNames() const
{
    QHash<int, QByteArray> names;
    names.insert(Qt::DisplayRole, "display");
    for (int i = 0; i < m_roles.size(); ++i)
        names.insert(Qt::UserRole + 1 + i, m_roles[i].toUtf8());
    return names;
}

int VariantListModel::roleId(const QString &name) const
{
    const int i = int(m_roles.indexOf(name));
    return i < 0 ? -1 : Qt::UserRole + 1 + i;
}

QVariantMap VariantListModel::get(int row) const
{
    return row >= 0 && row < m_rows.size() ? m_rows[row] : QVariantMap{};
}

bool VariantListModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    const int i = role - Qt::UserRole - 1;
    if (!index.isValid() || index.row() >= m_rows.size() || i < 0 || i >= m_roles.size())
        return false;
    m_rows[index.row()].insert(m_roles[i], value);
    Q_EMIT dataChanged(index, index, {role});
    Q_EMIT edited(index.row(), m_roles[i], value);
    return true;
}

Qt::ItemFlags VariantListModel::flags(const QModelIndex &index) const
{
    return QAbstractListModel::flags(index) | Qt::ItemIsEditable;
}

void VariantListModel::setRows(const QVariantList &rows)
{
    QList<QVariantMap> next;
    for (const QVariant &v : rows)
        next.append(v.toMap());

    // same keys in the same order: update in place, delegates keep their state
    bool sameKeys = next.size() == m_rows.size();
    for (int i = 0; sameKeys && i < next.size(); ++i)
        sameKeys = next[i].value(m_key) == m_rows[i].value(m_key);
    if (sameKeys) {
        for (int i = 0; i < next.size(); ++i) {
            if (next[i] != m_rows[i]) {
                m_rows[i] = next[i];
                Q_EMIT dataChanged(index(i), index(i));
            }
        }
        return;
    }
    beginResetModel();
    m_rows = next;
    endResetModel();
    Q_EMIT countChanged();
}

} // namespace pw
