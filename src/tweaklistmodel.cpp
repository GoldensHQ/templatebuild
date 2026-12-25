#include "tweaklistmodel.h"

TweakListModel::TweakListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TweakListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant TweakListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();
    static const QHash<int, QString> keys = {
        {IdRole, QStringLiteral("id")},
        {LabelRole, QStringLiteral("label")},
        {DescriptionRole, QStringLiteral("description")},
        {KindRole, QStringLiteral("kind")},
        {DefaultOnRole, QStringLiteral("defaultOn")},
        {PathSummaryRole, QStringLiteral("pathSummary")},
        {RiskRole, QStringLiteral("risk")},
        {MinVersionRole, QStringLiteral("minVersion")},
        {MaxVersionRole, QStringLiteral("maxVersion")},
        {ControlSummaryRole, QStringLiteral("controlSummary")},
    };
    const auto found = keys.constFind(role);
    if (found == keys.constEnd())
        return QVariant();
    return m_rows[index.row()].value(*found);
}

QHash<int, QByteArray> TweakListModel::roleNames() const
{
    return {
        {IdRole, "id"},
        {LabelRole, "label"},
        {DescriptionRole, "description"},
        {KindRole, "kind"},
        {DefaultOnRole, "defaultOn"},
        {PathSummaryRole, "pathSummary"},
        {RiskRole, "risk"},
        {MinVersionRole, "minVersion"},
        {MaxVersionRole, "maxVersion"},
        {ControlSummaryRole, "controlSummary"},
    };
}

void TweakListModel::reset(const QVariantList &rows)
{
    beginResetModel();
    m_rows.clear();
    m_rows.reserve(rows.size());
    for (const QVariant &row : rows)
        m_rows.append(row.toMap());
    endResetModel();
}

QVariantList TweakListModel::snapshot() const
{
    QVariantList rows;
    rows.reserve(m_rows.size());
    for (const QVariantMap &row : m_rows)
        rows.append(QVariant(row));
    return rows;
}
