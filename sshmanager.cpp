#include "sshmanager.h"
#include <QDebug>
#include <QFile>
#include <QEventLoop>

SshManager::SshManager(QObject *parent) : QObject(parent) {}

SshManager::~SshManager()
{
    disconnectFromHost();
}

void SshManager::connectToHost(const QString &host, int port,
                                const QString &user, const QString &password)
{
    sshConnParams.setHost(host);
    sshConnParams.setPort(port);
    sshConnParams.setUserName(user);
    sshConnParams.setPassword(password);
    sshConnParams.authenticationType = QSsh::SshConnectionParameters::AuthenticationTypePassword;
    sshConnParams.timeout = 10;

    m_connection = new QSsh::SshConnection(sshConnParams, this);

    connect(m_connection, &QSsh::SshConnection::connected,
            this, &SshManager::onConnected);
    connect(m_connection, &QSsh::SshConnection::error,
            this, &SshManager::onError);
    connect(m_connection, &QSsh::SshConnection::disconnected,
            this, &SshManager::disconnected);

    m_connection->connectToHost();
}

void SshManager::onConnected()
{
    qDebug() << "SSH connected";
    setConnctionStatus(1);
    emit connected();
}

void SshManager::onError()
{
    qDebug() << "SSH connect error";
    emit errorOccurred(m_connection->errorString());
}

// ─── 执行命令 ────────────────────────────────────────────
void SshManager::executeCommand(const QString &command)
{
    auto *runner = new QSsh::SshRemoteProcessRunner(this);

    connect(runner, &QSsh::SshRemoteProcessRunner::processClosed,
            this, [this, runner](int exitCode) {
        QString output = QString::fromUtf8(runner->readAllStandardOutput());
        QString errOutput = QString::fromUtf8(runner->readAllStandardError());
        if (!errOutput.isEmpty())
            qWarning() << "stderr:" << errOutput;
        emit commandFinished(exitCode, output);
        runner->deleteLater();
    });

    connect(runner, &QSsh::SshRemoteProcessRunner::connectionError,
            this, [this, runner]() {
        emit errorOccurred(runner->lastConnectionErrorString());
        runner->deleteLater();
    });

    runner->run(command.toUtf8(), sshConnParams);
}

// ─── 上传文件 ────────────────────────────────────────────
void SshManager::uploadFile(const QString &localPath, const QString &remotePath)
{
    auto sftp = m_connection->createSftpChannel();

    connect(sftp.data(), &QSsh::SftpChannel::initialized, this,
            [this, sftp, localPath, remotePath]() {
        auto jobId = sftp->uploadFile(localPath, remotePath,
                                       QSsh::SftpOverwriteExisting);
        connect(sftp.data(), &QSsh::SftpChannel::finished, this,
                [this, sftp, jobId](QSsh::SftpJobId id, QSsh::SftpError error, const QString &errorString) {
            if (id != jobId) return;
            if (error == QSsh::SftpError::NoError) {
                emit uploadFinished(true);
            } else {
                qWarning() << "Upload error:" << errorString;
                emit uploadFinished(false);
            }
        });
    });

    connect(sftp.data(), &QSsh::SftpChannel::channelError, this,
            [this](const QString &reason) {
        emit errorOccurred("SFTP error: " + reason);
        emit uploadFinished(false);
    });

    sftp->initialize();
}

// ─── 下载文件 ────────────────────────────────────────────
void SshManager::downloadFile(const QString &remotePath, const QString &localPath)
{
    auto sftp = m_connection->createSftpChannel();

    connect(sftp.data(), &QSsh::SftpChannel::initialized, this,
            [this, sftp, remotePath, localPath]() {
        auto jobId = sftp->downloadFile(remotePath, localPath,
                                         QSsh::SftpOverwriteExisting);
        connect(sftp.data(), &QSsh::SftpChannel::finished, this,
                [this, sftp, jobId](QSsh::SftpJobId id, QSsh::SftpError error, const QString &errorString) {
            if (id != jobId) return;
            if (error == QSsh::SftpError::NoError) {
                emit downloadFinished(true);
            } else {
                qWarning() << "Download error:" << errorString;
                emit downloadFinished(false);
            }
        });
    });

    connect(sftp.data(), &QSsh::SftpChannel::channelError, this,
            [this](const QString &reason) {
        emit errorOccurred("SFTP error: " + reason);
        emit downloadFinished(false);
    });

    sftp->initialize();
}

int SshManager::executeCommandSync(const QString &command, QString &output)
{
    QEventLoop loop;
    int exitCode = -1;

    auto *runner = new QSsh::SshRemoteProcessRunner(this);

    connect(runner, &QSsh::SshRemoteProcessRunner::processClosed,
            this, [&](int code) {
        output = QString::fromUtf8(runner->readAllStandardOutput());
        exitCode = runner->processExitCode();
        loop.quit();
    });

    connect(runner, &QSsh::SshRemoteProcessRunner::connectionError,
            this, [&]() {
        output = runner->lastConnectionErrorString();
        exitCode = -1;
        loop.quit();
    });

    runner->run(command.toUtf8(), sshConnParams);
    loop.exec();

    runner->deleteLater();
    qDebug("exit code:%d", exitCode);
    return exitCode;  // 返回 exitCode，调用方自己判断
}

bool SshManager::uploadFileSync(const QString &localPath, const QString &remotePath)
{
    QEventLoop loop;
    bool success = false;

    auto sftp = m_connection->createSftpChannel();

    connect(sftp.data(), &QSsh::SftpChannel::finished, this,
            [&](QSsh::SftpJobId job, const QSsh::SftpError errorType, const QString &error) {
        Q_UNUSED(job)
        success = (errorType == QSsh::SftpError::NoError);
        if (!success)
            qWarning() << "Upload error:" << error;
        loop.quit();
    });

    connect(sftp.data(), &QSsh::SftpChannel::channelError, this,
            [&](const QString &reason) {
        qWarning() << "SFTP channel error:" << reason;
        success = false;
        loop.quit();
    });

    connect(sftp.data(), &QSsh::SftpChannel::initialized, this, [&]() {
        sftp->uploadFile(localPath, remotePath, QSsh::SftpOverwriteExisting);
    });

    sftp->initialize();
    loop.exec();

    return success;
}

bool SshManager::downloadFileSync(const QString &remotePath, const QString &localPath)
{
    QEventLoop loop;
    bool success = false;

    auto sftp = m_connection->createSftpChannel();

    connect(sftp.data(), &QSsh::SftpChannel::finished, this,
            [&](QSsh::SftpJobId job, const QSsh::SftpError errorType, const QString &error) {
        Q_UNUSED(job)
        success = (errorType == QSsh::SftpError::NoError);
        if (!success)
            qWarning() << "Download error:" << error;
        loop.quit();
    });

    connect(sftp.data(), &QSsh::SftpChannel::channelError, this,
            [&](const QString &reason) {
        qWarning() << "SFTP channel error:" << reason;
        success = false;
        loop.quit();
    });

    connect(sftp.data(), &QSsh::SftpChannel::initialized, this, [&]() {
        sftp->downloadFile(remotePath, localPath, QSsh::SftpOverwriteExisting);
    });

    sftp->initialize();
    loop.exec();

    return success;
}

void SshManager::disconnectFromHost()
{
    if (m_connection) {
        m_connection->disconnectFromHost();
        m_connection->deleteLater();
        m_connection = nullptr;
        qDebug() << "SSH disconnected";
        setConnctionStatus(0);
    }
}
