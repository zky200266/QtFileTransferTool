# 基于 Qt 的网络文件传输工具

## 项目说明

本项目用于嵌入式系统设计期末课程设计的基础要求：

- 使用 Qt 设计网络文件传输工具；
- Windows 平台与树莓派 ARM 平台之间互传文件；
- Windows 端使用 Qt Creator 编译；
- 树莓派端在 ARM 平台上直接使用 qmake + make 编译；
- 通信方式采用 TCP。

## 开发环境

Windows 端：

- Qt 5.15.2
- Qt Creator
- MinGW 8.1.0 64-bit

树莓派端：

- Raspberry Pi OS
- Qt5 开发包
- qmake
- make / g++

树莓派安装命令：

```bash
sudo apt update
sudo apt install -y build-essential qtbase5-dev qtchooser qt5-qmake qtbase5-dev-tools
```

## Windows 编译方法

1. 打开 Qt Creator。
2. 选择 `文件 -> 打开文件或项目`。
3. 选择 `QtFileTransferTool.pro`。
4. 构建套件选择 `Desktop Qt 5.15.2 MinGW 64-bit`。
5. 点击运行。

## 树莓派编译方法

将项目复制到树莓派后，在项目目录执行：

```bash
qmake
make
./QtFileTransferTool
```

## 使用方法

假设树莓派作为服务器，Windows 作为客户端：

1. 树莓派运行程序，端口填写 `8899`，点击“启动服务器”。
2. 在树莓派终端输入 `hostname -I` 查看 IP 地址。
3. Windows 运行程序，在“对方 IP”输入树莓派 IP，端口输入 `8899`，点击“连接服务器”。
4. Windows 点击“选择文件”，选择需要发送的文件。
5. Windows 点击“发送文件”。
6. 树莓派程序会接收文件，并保存到界面显示的接收目录。

反向传输也可以：Windows 启动服务器，树莓派连接 Windows IP 并发送文件。

## 通信协议

本程序使用简单自定义协议：

```text
MAGIC        4 字节，固定为 QFT1
FILE_SIZE    8 字节，文件大小
NAME_LEN     4 字节，文件名长度
FILE_NAME    N 字节，UTF-8 文件名
FILE_DATA    文件内容
```

接收端采用状态机处理 TCP 粘包和半包问题，保证即使文件头和文件内容分多次到达也能正确接收。
