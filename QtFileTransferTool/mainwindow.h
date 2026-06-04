#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTcpServer>
#include <QTcpSocket>
#include <QFile>
#include <QByteArray>

class QLineEdit;
class QPushButton;
class QTextEdit;
class QLabel;
class QProgressBar;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void startServer();
    void connectToServer();
    void chooseFile();
    void chooseSaveDir();
    void sendSelectedFile();
    void onNewConnection();
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError error);

private:
    enum ReceiveState {
        WaitingHeader,
        WaitingFileName,
        ReceivingFileData
    };

    void createUi();
    void log(const QString &message);
    void setSocket(QTcpSocket *socket);
    void resetReceiveState();
    QString makeUniquePath(const QString &dir, const QString &fileName) const;
    QString safeFileName(const QString &fileName) const;
    void processReceiveBuffer();

private:
    QTcpServer *m_server;
    QTcpSocket *m_socket;

    QLineEdit *m_ipEdit;
    QLineEdit *m_portEdit;
    QLineEdit *m_fileEdit;
    QLineEdit *m_saveDirEdit;
    QPushButton *m_startServerButton;
    QPushButton *m_connectButton;
    QPushButton *m_chooseFileButton;
    QPushButton *m_sendButton;
    QPushButton *m_chooseSaveDirButton;
    QLabel *m_statusLabel;
    QProgressBar *m_progressBar;
    QTextEdit *m_logEdit;

    QByteArray m_receiveBuffer;
    ReceiveState m_receiveState;
    quint64 m_receiveFileSize;
    quint64 m_receivedBytes;
    quint32 m_receiveNameLength;
    QString m_receiveFileName;
    QFile *m_receivingFile;
};

#endif // MAINWINDOW_H
