// listmodel.h - a list model whose rows are QVariantMaps. The role names are
// fixed at construction so QML delegates can read them as `model.Name`.
// Rows are matched by a key role: an update keeps existing delegates alive
// (no reset while the user is looking at the list).
#pragma once

#include <QAbstractListModel>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace pw {

class VariantListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    VariantListModel(const QStringList &roles, const QString &keyRole, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setRows(const QVariantList &rows);
    // a delegate wrote `model.Volume = x`: the owner applies it
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    Q_INVOKABLE QVariantMap get(int row) const;
    // bluedevil SharedDevicesStateProxyModel API: Windows has no pending calls to track
    Q_INVOKABLE void registerPendingCallForDeviceUbi(const QVariant &call, const QString &ubi) { Q_UNUSED(call) Q_UNUSED(ubi) }
    int roleId(const QString &name) const;

Q_SIGNALS:
    void countChanged();
    void edited(int row, const QString &role, const QVariant &value);

private:
    QStringList m_roles;
    QString m_key;
    QList<QVariantMap> m_rows;
};

} // namespace pw
