#include "mainwindow.h"

#include <QApplication>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QTextEdit>
#include <QLabel>
#include <QProgressBar>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QDataStream>
#include <QHostAddress>
#include <QMessageBox>
#include <QStandardPaths>
#include <QDebug>

static const quint32 PROTOCOL_MAGIC = 0x51465431; // ASCII: QFT1
static const int HEADER_SIZE = 16;                // magic(4) + fileSize(8) + nameLength(4)
static const int BLOCK_SIZE = 64 * 1024;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_server(new QTcpServer(this)),
      m_socket(nullptr),
      m_receiveState(WaitingHeader),
      m_receiveFileSize(0),
      m_receivedBytes(0),
      m_receiveNameLength(0),
      m_receivingFile(nullptr)
{
    createUi();
    connect(m_server, &QTcpServer::newConnection, this, &MainWindow::onNewConnection);
    log("程序已启动。可选择：一端启动服务器，另一端输入 IP 连接服务器。");
}

MainWindow::~MainWindow()
{
    if (m_receivingFile) {
        m_receivingFile->close();
        delete m_receivingFile;
        m_receivingFile = nullptr;
    }
}

void MainWindow::createUi()
{
    QWidget *central = new QWidget(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(central);

    QGridLayout *grid = new QGridLayout();

    m_ipEdit = new QLineEdit("127.0.0.1", this);
    m_portEdit = new QLineEdit("8899", this);
    m_fileEdit = new QLineEdit(this);
    m_fileEdit->setReadOnly(true);

    QString defaultDir = QStandardPaths::writableLocation(QStandardPaths::HomeLocation) + "/QtReceivedFiles";
    QDir().mkpath(defaultDir);
    m_saveDirEdit = new QLineEdit(defaultDir, this);
    m_saveDirEdit->setReadOnly(true);

    m_startServerButton = new QPushButton("启动服务器", this);
    m_connectButton = new QPushButton("连接服务器", this);
    m_chooseFileButton = new QPushButton("选择文件", this);
    m_sendButton = new QPushButton("发送文件", this);
    m_chooseSaveDirButton = new QPushButton("选择接收目录", this);

    m_statusLabel = new QLabel("状态：未连接", this);
    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);

    m_logEdit = new QTextEdit(this);
    m_logEdit->setReadOnly(true);

    grid->addWidget(new QLabel("对方 IP：", this), 0, 0);
    grid->addWidget(m_ipEdit, 0, 1);
    grid->addWidget(new QLabel("端口：", this), 0, 2);
    grid->addWidget(m_portEdit, 0, 3);
    grid->addWidget(m_startServerButton, 0, 4);
    grid->addWidget(m_connectButton, 0, 5);

    grid->addWidget(new QLabel("待发送文件：", this), 1, 0);
    grid->addWidget(m_fileEdit, 1, 1, 1, 3);
    grid->addWidget(m_chooseFileButton, 1, 4);
    grid->addWidget(m_sendButton, 1, 5);

    grid->addWidget(new QLabel("接收目录：", this), 2, 0);
    grid->addWidget(m_saveDirEdit, 2, 1, 1, 4);
    grid->addWidget(m_chooseSaveDirButton, 2, 5);

    mainLayout->addLayout(grid);
    mainLayout->addWidget(m_statusLabel);
    mainLayout->addWidget(m_progressBar);
    mainLayout->addWidget(new QLabel("运行日志：", this));
    mainLayout->addWidget(m_logEdit);

    setCentralWidget(central);
    resize(850, 520);
    setWindowTitle("基于 Qt 的网络文件传输工具");

    connect(m_startServerButton, &QPushButton::clicked, this, &MainWindow::startServer);
    connect(m_connectButton, &QPushButton::clicked, this, &MainWindow::connectToServer);
    connect(m_chooseFileButton, &QPushButton::clicked, this, &MainWindow::chooseFile);
    connect(m_sendButton, &QPushButton::clicked, this, &MainWindow::sendSelectedFile);
    connect(m_chooseSaveDirButton, &QPushButton::clicked, this, &MainWindow::chooseSaveDir);
}

void MainWindow::log(const QString &message)
{
    QString time = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    m_logEdit->append(QString("[%1] %2").arg(time, message));
}

void MainWindow::startServer()
{
    quint16 port = m_portEdit->text().toUShort();
    if (port == 0) {
        QMessageBox::warning(this, "端口错误", "请输入正确的端口号，例如 8899。");
        return;
    }

    if (m_server->isListening()) {
        m_server->close();
    }

    if (!m_server->listen(QHostAddress::Any, port)) {
        QMessageBox::critical(this, "启动失败", "服务器启动失败：" + m_server->errorString());
        return;
    }

    m_statusLabel->setText(QString("状态：服务器已启动，监听端口 %1").arg(port));
    log(QString("服务器已启动，监听端口：%1。请在另一台设备输入本机 IP 连接。" ).arg(port));
}

void MainWindow::connectToServer()
{
    QString ip = m_ipEdit->text().trimmed();
    quint16 port = m_portEdit->text().toUShort();

    if (ip.isEmpty() || port == 0) {
        QMessageBox::warning(this, "连接参数错误", "请输入正确的 IP 地址和端口号。");
        return;
    }

    QTcpSocket *socket = new QTcpSocket(this);
    setSocket(socket);
    log(QString("正在连接服务器 %1:%2 ...").arg(ip).arg(port));
    socket->connectToHost(ip, port);
}

void MainWindow::chooseFile()
{
    QString path = QFileDialog::getOpenFileName(this, "选择要发送的文件");
    if (!path.isEmpty()) {
        m_fileEdit->setText(path);
        log("已选择文件：" + path);
    }
}

void MainWindow::chooseSaveDir()
{
    QString dir = QFileDialog::getExistingDirectory(this, "选择接收文件保存目录", m_saveDirEdit->text());
    if (!dir.isEmpty()) {
        m_saveDirEdit->setText(dir);
        log("接收目录已设置为：" + dir);
    }
}

void MainWindow::sendSelectedFile()
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState) {
        QMessageBox::warning(this, "未连接", "请先启动服务器并建立连接。两端连接成功后才能发送文件。");
        return;
    }

    QString filePath = m_fileEdit->text().trimmed();
    if (filePath.isEmpty()) {
        QMessageBox::warning(this, "未选择文件", "请先选择要发送的文件。");
        return;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, "文件错误", "无法打开文件：" + file.errorString());
        return;
    }

    QFileInfo info(filePath);
    QByteArray fileNameBytes = info.fileName().toUtf8();
    quint64 fileSize = static_cast<quint64>(file.size());

    QByteArray header;
    QDataStream out(&header, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::BigEndian);
    out << PROTOCOL_MAGIC;
    out << fileSize;
    out << static_cast<quint32>(fileNameBytes.size());
    header.append(fileNameBytes);

    m_socket->write(header);
    if (!m_socket->waitForBytesWritten(3000)) {
        log("文件头发送失败：" + m_socket->errorString());
        return;
    }

    log(QString("开始发送文件：%1，大小：%2 字节").arg(info.fileName()).arg(fileSize));
    m_progressBar->setValue(0);

    quint64 sentBytes = 0;
    while (!file.atEnd()) {
        QByteArray block = file.read(BLOCK_SIZE);
        qint64 written = m_socket->write(block);
        if (written < 0) {
            log("发送失败：" + m_socket->errorString());
            file.close();
            return;
        }

        if (!m_socket->waitForBytesWritten(3000)) {
            log("等待发送超时：" + m_socket->errorString());
            file.close();
            return;
        }

        sentBytes += static_cast<quint64>(block.size());
        int percent = fileSize == 0 ? 100 : static_cast<int>((sentBytes * 100) / fileSize);
        m_progressBar->setValue(percent);
        QApplication::processEvents();
    }

    file.close();
    m_progressBar->setValue(100);
    log("文件发送完成：" + info.fileName());
}

void MainWindow::onNewConnection()
{
    QTcpSocket *socket = m_server->nextPendingConnection();
    setSocket(socket);
    QString peer = socket->peerAddress().toString() + ":" + QString::number(socket->peerPort());
    m_statusLabel->setText("状态：客户端已连接 " + peer);
    log("客户端已连接：" + peer);
}

void MainWindow::onConnected()
{
    m_statusLabel->setText("状态：已连接服务器");
    log("已成功连接服务器。现在可以选择文件发送。");
}

void MainWindow::onDisconnected()
{
    m_statusLabel->setText("状态：连接已断开");
    log("连接已断开。需要继续传输时，请重新连接。 ");
    resetReceiveState();
}

void MainWindow::onReadyRead()
{
    if (!m_socket) {
        return;
    }
    m_receiveBuffer.append(m_socket->readAll());
    processReceiveBuffer();
}

void MainWindow::onSocketError(QAbstractSocket::SocketError)
{
    if (m_socket) {
        log("网络错误：" + m_socket->errorString());
    }
}

void MainWindow::setSocket(QTcpSocket *socket)
{
    if (m_socket && m_socket != socket) {
        m_socket->disconnect(this);
        m_socket->deleteLater();
    }

    m_socket = socket;
    resetReceiveState();

    connect(m_socket, &QTcpSocket::connected, this, &MainWindow::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &MainWindow::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &MainWindow::onReadyRead);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_socket, &QTcpSocket::errorOccurred, this, &MainWindow::onSocketError);
#else
    connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error), this, &MainWindow::onSocketError);
#endif
}

void MainWindow::resetReceiveState()
{
    m_receiveBuffer.clear();
    m_receiveState = WaitingHeader;
    m_receiveFileSize = 0;
    m_receivedBytes = 0;
    m_receiveNameLength = 0;
    m_receiveFileName.clear();

    if (m_receivingFile) {
        m_receivingFile->close();
        delete m_receivingFile;
        m_receivingFile = nullptr;
    }
}

QString MainWindow::safeFileName(const QString &fileName) const
{
    QString name = QFileInfo(fileName).fileName();
    if (name.isEmpty()) {
        name = "received_file";
    }
    return name;
}

QString MainWindow::makeUniquePath(const QString &dir, const QString &fileName) const
{
    QDir saveDir(dir);
    if (!saveDir.exists()) {
        saveDir.mkpath(".");
    }

    QString safeName = safeFileName(fileName);
    QString basePath = saveDir.filePath(safeName);
    if (!QFile::exists(basePath)) {
        return basePath;
    }

    QFileInfo info(safeName);
    QString baseName = info.completeBaseName();
    QString suffix = info.suffix();
    QString time = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QString newName = suffix.isEmpty()
            ? QString("%1_%2").arg(baseName, time)
            : QString("%1_%2.%3").arg(baseName, time, suffix);
    return saveDir.filePath(newName);
}

void MainWindow::processReceiveBuffer()
{
    while (true) {
        if (m_receiveState == WaitingHeader) {
            if (m_receiveBuffer.size() < HEADER_SIZE) {
                return;
            }

            QByteArray header = m_receiveBuffer.left(HEADER_SIZE);
            m_receiveBuffer.remove(0, HEADER_SIZE);

            QDataStream in(header);
            in.setByteOrder(QDataStream::BigEndian);
            quint32 magic = 0;
            in >> magic;
            in >> m_receiveFileSize;
            in >> m_receiveNameLength;

            if (magic != PROTOCOL_MAGIC) {
                log("接收失败：协议头错误。请确认两端运行的是同一个程序。 ");
                resetReceiveState();
                return;
            }

            if (m_receiveNameLength == 0 || m_receiveNameLength > 1024) {
                log("接收失败：文件名长度异常。 ");
                resetReceiveState();
                return;
            }

            m_receiveState = WaitingFileName;
        }

        if (m_receiveState == WaitingFileName) {
            if (m_receiveBuffer.size() < static_cast<int>(m_receiveNameLength)) {
                return;
            }

            QByteArray nameBytes = m_receiveBuffer.left(static_cast<int>(m_receiveNameLength));
            m_receiveBuffer.remove(0, static_cast<int>(m_receiveNameLength));
            m_receiveFileName = QString::fromUtf8(nameBytes);

            QString savePath = makeUniquePath(m_saveDirEdit->text(), m_receiveFileName);
            m_receivingFile = new QFile(savePath, this);
            if (!m_receivingFile->open(QIODevice::WriteOnly)) {
                log("无法创建接收文件：" + m_receivingFile->errorString());
                resetReceiveState();
                return;
            }

            m_receivedBytes = 0;
            m_progressBar->setValue(0);
            m_receiveState = ReceivingFileData;
            log(QString("开始接收文件：%1，大小：%2 字节，保存到：%3")
                .arg(safeFileName(m_receiveFileName))
                .arg(m_receiveFileSize)
                .arg(savePath));

            if (m_receiveFileSize == 0) {
                m_receivingFile->close();
                delete m_receivingFile;
                m_receivingFile = nullptr;
                m_progressBar->setValue(100);
                log("空文件接收完成：" + safeFileName(m_receiveFileName));
                m_receiveState = WaitingHeader;
            }
        }

        if (m_receiveState == ReceivingFileData) {
            if (m_receiveBuffer.isEmpty()) {
                return;
            }

            quint64 remaining = m_receiveFileSize - m_receivedBytes;
            int writeSize = static_cast<int>(qMin<quint64>(remaining, static_cast<quint64>(m_receiveBuffer.size())));
            QByteArray data = m_receiveBuffer.left(writeSize);
            m_receiveBuffer.remove(0, writeSize);

            if (m_receivingFile) {
                m_receivingFile->write(data);
            }
            m_receivedBytes += static_cast<quint64>(writeSize);

            int percent = m_receiveFileSize == 0 ? 100 : static_cast<int>((m_receivedBytes * 100) / m_receiveFileSize);
            m_progressBar->setValue(percent);

            if (m_receivedBytes >= m_receiveFileSize) {
                QString finishedName = safeFileName(m_receiveFileName);
                if (m_receivingFile) {
                    m_receivingFile->flush();
                    m_receivingFile->close();
                    delete m_receivingFile;
                    m_receivingFile = nullptr;
                }

                m_progressBar->setValue(100);
                log("文件接收完成：" + finishedName);
                m_receiveState = WaitingHeader;
                m_receiveFileSize = 0;
                m_receivedBytes = 0;
                m_receiveNameLength = 0;
                m_receiveFileName.clear();

                // 继续循环，处理缓冲区中可能已经到达的下一个文件。
            }
        }
    }
}
