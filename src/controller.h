#pragma once

#include "json.h"
#include "validation.h"

#include <QByteArray>
#include <QMap>
#include <QObject>
#include <QString>
#include <QVariantList>

#include "tweaklistmodel.h"

class Controller : public QObject {
    Q_OBJECT
    Q_PROPERTY(TweakListModel *tweakModel READ tweakModel CONSTANT)
    Q_PROPERTY(QString title READ title NOTIFY metaChanged)
    Q_PROPERTY(QString author READ author NOTIFY metaChanged)
    Q_PROPERTY(QString description READ description NOTIFY metaChanged)
    Q_PROPERTY(QString formatVersion READ formatVersion NOTIFY metaChanged)
    Q_PROPERTY(int tweakCount READ tweakCount NOTIFY tweaksChanged)
    Q_PROPERTY(int defaultOnCount READ defaultOnCount NOTIFY tweaksChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex NOTIFY selectedChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectedChanged)
    Q_PROPERTY(QString selLabel READ selLabel NOTIFY selectedChanged)
    Q_PROPERTY(QString selId READ selId NOTIFY selectedChanged)
    Q_PROPERTY(QString selDescription READ selDescription NOTIFY selectedChanged)
    Q_PROPERTY(bool selDefault READ selDefault NOTIFY selectedChanged)
    Q_PROPERTY(QString selMinVersion READ selMinVersion NOTIFY selectedChanged)
    Q_PROPERTY(QString selMaxVersion READ selMaxVersion NOTIFY selectedChanged)
    Q_PROPERTY(QString selRisk READ selRisk NOTIFY selectedChanged)
    Q_PROPERTY(int selWritesOffCount READ selWritesOffCount NOTIFY selectedChanged)
    Q_PROPERTY(QString selControlType READ selControlType NOTIFY selectedChanged)
    Q_PROPERTY(QString selCtrlMin READ selCtrlMin NOTIFY selectedChanged)
    Q_PROPERTY(QString selCtrlMax READ selCtrlMax NOTIFY selectedChanged)
    Q_PROPERTY(QString selCtrlStep READ selCtrlStep NOTIFY selectedChanged)
    Q_PROPERTY(QString selCtrlDefault READ selCtrlDefault NOTIFY selectedChanged)
    Q_PROPERTY(QString selCtrlMaxLength READ selCtrlMaxLength NOTIFY selectedChanged)
    Q_PROPERTY(QString selChoices READ selChoices NOTIFY selectedChanged)
    Q_PROPERTY(QVariantList selectedWrites READ selectedWrites NOTIFY selectedChanged)
    Q_PROPERTY(QVariantList selectedWritesOff READ selectedWritesOff NOTIFY selectedChanged)
    Q_PROPERTY(int selectedWriteCount READ selectedWriteCount NOTIFY selectedChanged)
    Q_PROPERTY(QVariantList issues READ issues NOTIFY issuesChanged)
    Q_PROPERTY(int errorCount READ errorCount NOTIFY issuesChanged)
    Q_PROPERTY(int warningCount READ warningCount NOTIFY issuesChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY fileNameChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY fileNameChanged)
    Q_PROPERTY(QString goldenStatus READ goldenStatus NOTIFY goldenChanged)
    Q_PROPERTY(bool goldenOk READ goldenOk NOTIFY goldenChanged)
    Q_PROPERTY(bool goldenAvailable READ goldenAvailable CONSTANT)

public:
    explicit Controller(QObject *parent = nullptr);

    TweakListModel *tweakModel() const { return m_model; }
    QString title() const { return m_title; }
    QString author() const { return m_author; }
    QString description() const { return m_description; }
    QString formatVersion() const { return m_format; }
    int tweakCount() const { return m_tweaks.size(); }
    int defaultOnCount() const;
    int selectedIndex() const { return m_selected; }
    bool hasSelection() const { return m_selected >= 0 && m_selected < m_tweaks.size(); }
    QString selLabel() const;
    QString selId() const;
    QString selDescription() const;
    bool selDefault() const;
    QString selMinVersion() const;
    QString selMaxVersion() const;
    QString selRisk() const;
    int selWritesOffCount() const;
    QString selControlType() const;
    QString selCtrlMin() const;
    QString selCtrlMax() const;
    QString selCtrlStep() const;
    QString selCtrlDefault() const;
    QString selCtrlMaxLength() const;
    QString selChoices() const;
    QVariantList selectedWrites() const { return writesByState(false); }
    QVariantList selectedWritesOff() const { return writesByState(true); }
    int selectedWriteCount() const { return writesByState(false).size(); }
    QVariantList issues() const;
    int errorCount() const;
    int warningCount() const;
    QString status() const { return m_status; }
    bool dirty() const { return m_dirty; }
    QString fileName() const;
    QString filePath() const { return m_hasPath ? m_path : QString(); }
    QString goldenStatus() const { return m_goldenStatus; }
    bool goldenOk() const { return m_goldenOk; }
    bool goldenAvailable() const { return m_goldenAvailable; }

public slots:
    void setMeta(const QString &field, const QString &value);
    void addTweak(const QString &kind);
    void selectTweak(int index);
    void removeTweak(int index);
    void moveTweak(int index, int delta);
    void setSelectedText(const QString &field, const QString &value);
    void setSelectedDefault(bool value);
    void setControlType(const QString &kind);
    void setControlNumber(const QString &field, const QString &text);
    void setControlDefault(const QString &text);
    void setMaxLength(const QString &text);
    void setChoices(const QString &text);
    void addWrite(const QString &kind, bool off);
    void removeWrite(int index, bool off);
    void setWriteField(int index, const QString &field, const QString &value, bool off);
    void setWriteValue(int writeIndex, int keyIndex, const QString &key,
                       const QString &text, bool off);
    void addWriteValue(int writeIndex, bool off);
    void removeWriteValue(int writeIndex, int keyIndex, bool off);
    void attachFile(int writeIndex, const QVariant &url, bool off);
    void replaceMeta(const QString &title, const QString &author,
                     const QString &description, const QString &version);
    void newTemplate();
    void openUrl(const QVariant &url);
    bool saveUrl(const QVariant &url);
    void verifyWithGoldenNugget();
    void validateNow();

signals:
    void metaChanged();
    void tweaksChanged();
    void selectedChanged();
    void issuesChanged();
    void dirtyChanged();
    void fileNameChanged();
    void statusChanged();
    void goldenChanged();

private:
    TweakListModel *m_model;
    Json m_config;
    Json::Array m_tweaks;
    QMap<QString, QByteArray> m_files;
    QString m_path;
    bool m_hasPath = false;
    bool m_dirty = false;
    int m_selected = -1;
    QVector<validation::Issue> m_issues;
    QString m_status;
    QString m_goldenStatus;
    bool m_goldenOk = false;
    bool m_goldenAvailable = false;
    QString m_title;
    QString m_author;
    QString m_description;
    QString m_format;

    void refresh();
    Json configDict() const;
    void validate();
    void touch(bool model = false, bool selected = false);
    Json *selectedTweak();
    const Json *selectedTweak() const;
    void setStatus(const QString &text);
    Json *writeList(bool off);
    QVariantList writesByState(bool off) const;
    Json normalise(Json tweak) const;

    static QString slug(const QString &text);
    static QString controlSummary(const Json &tweak);
    static Json parseValue(const QString &text);
    static QString localPathFromUrl(const QVariant &url);
    static bool toPythonDouble(const Json &value, double &out);
    static qint64 toPythonInt(const Json &value, bool *ok = nullptr, qint64 fallback = 0);
    static Json numberFromDouble(double value);

    void reset();
};
