#include "upgradetool.h"
#include "./ui_upgradetool.h"
#include <QFileDialog>
#include <QMessageBox>
#include <quazip/quazip.h>
#include <quazip/quazipfile.h>
#include <quazip/JlCompress.h>

#define CONFIG_SECTION_IP "/config/ip"
#define CONFIG_SECTION_PATH "/config/path"

UpgradeTool::UpgradeTool(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::UpgradeTool)
{
    ui->setupUi(this);
    config = new QSettings(CONFIG_PATH, QSettings::IniFormat);
    QString ip = config->value(CONFIG_SECTION_IP).toString();
    QString path = config->value(CONFIG_SECTION_PATH).toString();
    ui->ipLineEdit->setText(ip);
    ui->pathLineEdit->setText(path);
    connect(&sshManager, &SshManager::errorOccurred, this, &UpgradeTool::SshManagerAlert);
    connect(&sshManager, &SshManager::connected, this, &UpgradeTool::SshManagerConnected);
    connect(&sshManager, &SshManager::disconnected, this, &UpgradeTool::SshManagerDisconnected);
}

UpgradeTool::~UpgradeTool()
{
    delete ui;
}

void UpgradeTool::on_browseBtn_clicked()
{
    QString fileName = QFileDialog::getOpenFileName(this, tr("Open File"), "", tr("All files (*.*)"));
    if (!fileName.isEmpty()) {
        ui->pathLineEdit->setText(fileName);
        QString path = ui->pathLineEdit->text();
        config->setValue(CONFIG_SECTION_PATH, path);
    }
}

void UpgradeTool::on_setIpBtn_clicked()
{
    QString ip = ui->ipLineEdit->text();
    config->setValue(CONFIG_SECTION_IP, ip);
}

void UpgradeTool::on_upgradeBtn_clicked()
{
    QString image_path = ui->pathLineEdit->text();

    QStringList extracted = JlCompress::extractDir(image_path, "./tmp/");
    sshManager.uploadFile(image_path, "/userdata/");
    if (extracted.isEmpty()) {
        qWarning() << "Unzip failed or zip is empty:" << image_path;
        return;
    }

    qDebug() << "Unzip success, extracted files:";
    for (const QString &file : extracted) {
        qDebug() << " " << file;
    }

    sshManager.executeCommand("cd / && mkdir testssh");
}

void UpgradeTool::on_connectBtn_clicked()
{
    QString ip = ui->ipLineEdit->text();
    if (sshManager.isConnected() == 0)
        sshManager.connectToHost(ip, 22, "root", "unit123");
    else
        sshManager.disconnectFromHost();
}

void UpgradeTool::SshManagerAlert(const QString &errStr)
{
    QMessageBox::critical(nullptr, "error", errStr);
}

void UpgradeTool::SshManagerConnected()
{
    ui->connectBtn->setStyleSheet("background-color: green; color: black;");
    ui->connectBtn->setText("Disconnect");
}

void UpgradeTool::SshManagerDisconnected()
{
    ui->connectBtn->setStyleSheet("background-color: white; color: black;");
    ui->connectBtn->setText("Connect");
}
