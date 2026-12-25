#pragma once

#include <QAbstractListModel>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class TweakListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        LabelRole = Qt::UserRole + 2,
        DescriptionRole = Qt::UserRole + 3,
        KindRole = Qt::UserRole + 4,
        DefaultOnRole = Qt::UserRole + 5,
        PathSummaryRole = Qt::UserRole + 6,
        RiskRole = Qt::UserRole + 7,
        MinVersionRole = Qt::UserRole + 8,
        MaxVersionRole = Qt::UserRole + 9,
        ControlSummaryRole = Qt::UserRole + 10,
    };

    explicit TweakListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void reset(const QVariantList &rows);

    Q_INVOKABLE QVariantList snapshot() const;

private:
    QVector<QVariantMap> m_rows;
};
