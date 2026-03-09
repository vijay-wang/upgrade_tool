#ifndef UPGRADETOOL_H
#define UPGRADETOOL_H

#include <QWidget>
#include <QSettings>
#include "sshmanager.h"

#ifdef QT_DEBUG
#define CONFIG_PATH "/home/wang/Downloads/config.ini"
#else
#define CONFIG_PATH "config.ini"
#endif

QT_BEGIN_NAMESPACE
namespace Ui { class UpgradeTool; }
QT_END_NAMESPACE

enum class UpgradeState
{
    STARTING,
    UNCOMPRESS,
    UPLOADING,
    VERIFYING,
    REBOOTING,
    COMPLETE,
    FAILED
};

class UpgradeTool : public QWidget
{
    Q_OBJECT

public:
    UpgradeTool(QWidget *parent = nullptr);
    ~UpgradeTool();

private slots:
    void on_browseBtn_clicked();

    void on_setIpBtn_clicked();

    void on_upgradeBtn_clicked();

    void on_connectBtn_clicked();

    void SshManagerAlert(const QString &errStr);

    void SshManagerConnected();

    void SshManagerDisconnected();

    void setProgress(int progress);

    void changeStatus(QString state);

signals:
    void statusChanged(QString state);
    void progressChanged(int progress);

private:
    Ui::UpgradeTool *ui;
    QSettings *config;
    SshManager sshManager;
    void statusMachine(UpgradeState state, QString note);

    QString readMd5sumFile(const QString &filePath);

    bool deleteDirectory(const QString &path);
};
#endif // UPGRADETOOL_H
