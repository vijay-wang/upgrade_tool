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

private:
    Ui::UpgradeTool *ui;
    QSettings *config;
    SshManager sshManager;
};
#endif // UPGRADETOOL_H
