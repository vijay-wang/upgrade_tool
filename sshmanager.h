#pragma once
#include <QObject>
#include <QString>
#include <qssh/sshconnection.h>
#include <qssh/sshremoteprocessrunner.h>
#include <qssh/sftpchannel.h>

class SshManager : public QObject
{
    Q_OBJECT
public:
    explicit SshManager(QObject *parent = nullptr);
    ~SshManager();

    void connectToHost(const QString &host, int port,
                       const QString &user, const QString &password);
    void executeCommand(const QString &command);
    void uploadFile(const QString &localPath, const QString &remotePath);
    void downloadFile(const QString &remotePath, const QString &localPath);
    int executeCommandSync(const QString &command, QString &output);
    bool uploadFileSync(const QString &localPath, const QString &remotePath);
    bool downloadFileSync(const QString &remotePath, const QString &localPath);
    void disconnectFromHost();
    int isConnected() { return connectStatus; };

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &error);
    void commandFinished(int exitCode, const QString &output);
    void uploadFinished(bool success);
    void downloadFinished(bool success);

private slots:
    void onConnected();
    void onError();

private:
    QSsh::SshConnection *m_connection = nullptr;
    QSsh::SshConnectionParameters sshConnParams;
    inline void setConnctionStatus(int status) { connectStatus = status; };
    int connectStatus = 0;
};
