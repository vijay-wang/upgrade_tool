#include "upgradetool.h"
#include "./ui_upgradetool.h"
#include <QFileDialog>
#include <QMessageBox>
#include <quazip/quazip.h>
#include <quazip/quazipfile.h>
#include <quazip/JlCompress.h>
#include <QProgressBar>
#include <QTextEdit>
#include <QCheckBox>
#include <QDir>

#define CONFIG_SECTION_IP "/config/ip"
#define CONFIG_SECTION_PATH "/config/path"
#define UNZIP_DEST_DIR "./.tmp"
#define ARM_OTA_FILE "./.tmp/update.img"
#define ARM_OTA_DEST_FILE "/userdata/update.img"
#define ARM_OTA_CMD "sleep 2 && /usr/bin/update ota /userdata/update.img &"
#define MD5FILE "./.tmp/.md5sum"

UpgradeTool::UpgradeTool(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::UpgradeTool)
{
    ui->setupUi(this);
    ui->verifyCheckBox->setCheckState(Qt::CheckState::Checked);
    ui->progressBar->setRange(0, 100);
    ui->progressBar->setValue(0);
    config = new QSettings(CONFIG_PATH, QSettings::IniFormat);
    QString ip = config->value(CONFIG_SECTION_IP).toString();
    QString path = config->value(CONFIG_SECTION_PATH).toString();
    ui->ipLineEdit->setText(ip);
    ui->pathLineEdit->setText(path);
    connect(&sshManager, &SshManager::errorOccurred, this, &UpgradeTool::SshManagerAlert);
    connect(&sshManager, &SshManager::connected, this, &UpgradeTool::SshManagerConnected);
    connect(&sshManager, &SshManager::disconnected, this, &UpgradeTool::SshManagerDisconnected);
    connect(this, &UpgradeTool::progressChanged, this, &UpgradeTool::setProgress);
    connect(this, &UpgradeTool::statusChanged, this, &UpgradeTool::changeStatus);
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
    if (sshManager.isConnected() == 0) {
        QMessageBox::warning(nullptr, "Warning", "Device is not connected");
        return;
    }

    statusMachine(UpgradeState::STARTING, "Starting");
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

void UpgradeTool::statusMachine(UpgradeState state, QString note)
{
    emit statusChanged(note);

    switch(state) {
    case UpgradeState::STARTING: {
        emit progressChanged(0);
        statusMachine(UpgradeState::UNCOMPRESS, "Uncompressing");
        break;
    }
    case UpgradeState::UNCOMPRESS: {
        emit progressChanged(5);
        QString image_path = ui->pathLineEdit->text();
        QStringList extracted = JlCompress::extractDir(image_path, "./.tmp/");
        if (extracted.isEmpty()) {
            qWarning() << "Unzip failed or zip is empty:" << image_path;
            statusMachine(UpgradeState::FAILED, "Uncompress failed");
            return;
        }

        qDebug() << "Unzip success, extracted files:";
        for (const QString &file : extracted) {
            qDebug() << " " << file;
        }

        statusMachine(UpgradeState::UPLOADING, "Uploading");
        break;
    }
    case UpgradeState::UPLOADING: {
        bool success;
        int ret = -1;
        QString cmd_output;

        emit progressChanged(35);

        success = sshManager.uploadFileSync(ARM_OTA_FILE, ARM_OTA_DEST_FILE);
        if (success) {
            qDebug("Upload :%s successfully", ARM_OTA_FILE);
        } else {
            qDebug("Upload :%s failed", ARM_OTA_FILE);
            statusMachine(UpgradeState::FAILED, "Upload firmware of ARM failed");
            return;
        }

        ret = sshManager.executeCommandSync("sync", cmd_output);
        if (ret == 0) {
            qDebug() << "Sync successfully";
        } else {
            qDebug() << "Sync failed";
            statusMachine(UpgradeState::FAILED, "Sync file failed");
            return;
        }

        statusMachine(UpgradeState::VERIFYING, "Verifying");
        break;
    }
    case UpgradeState::VERIFYING: {
        int ret;
        QString cmd_output;
        QString md5sum;

        emit progressChanged(70);

        if (ui->verifyCheckBox->checkState() == Qt::CheckState::Checked) {
            md5sum=readMd5sumFile(MD5FILE);
            QString check_cmd = QString("echo %1  %2 | md5sum -c").arg(md5sum, ARM_OTA_DEST_FILE);
            qDebug() << "check_cmd:" << check_cmd;
            ret = sshManager.executeCommandSync(check_cmd, cmd_output);
            if (ret == 0) {
                qDebug() << "Verifying successfully";
            } else {
                qDebug() << "Verifying failed, output：" << cmd_output;
                statusMachine(UpgradeState::FAILED, "Verifying failed");
                return;
            }
        }

        statusMachine(UpgradeState::REBOOTING, "Rebooting");
        break;
    }
    case UpgradeState::REBOOTING: {
        int ret;
        QString cmd_output;

        emit progressChanged(95);
        ret = sshManager.executeCommandSync(ARM_OTA_CMD, cmd_output);
        if (ret == 0) {
            qDebug() << "Reboot successfully";
        } else {
            qDebug() << "Reboot failed, cmd output:" << cmd_output;
            statusMachine(UpgradeState::FAILED, "Reboot failed");
            return;
        }

        statusMachine(UpgradeState::COMPLETE, "Complete");
        break;
    }
    case UpgradeState::COMPLETE: {
        deleteDirectory(UNZIP_DEST_DIR);
        emit progressChanged(100);
        QMessageBox::information(this, "info",  "Please do not turn off the power, it will take a few more minutes to complete the upgrade");
        break;
    }
    case UpgradeState::FAILED:
    default: {
        deleteDirectory(UNZIP_DEST_DIR);
        QMessageBox::critical(this, "error", note);
        break;
    }
    }
}

void UpgradeTool::setProgress(int progress)
{
    ui->progressBar->setValue(progress);
}

void UpgradeTool::changeStatus(QString state)
{
    ui->progressBar->setFormat(state + "        %p%");
}

QString UpgradeTool::readMd5sumFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Cannot open file:" << filePath;
        return QString();
    }

    QString md5 = QString::fromUtf8(file.readLine()).trimmed();
    file.close();

    return md5;
}

bool UpgradeTool::deleteDirectory(const QString &path)
{
    QDir dir(path);
    if (!dir.exists()) {
        return false;
    }

    return dir.removeRecursively();
}
