#include "upgradetool.h"
#include "./ui_upgradetool.h"
#include <QFileDialog>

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

