#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSerialPortInfo>
#include <QQueue>
#include <QMap>
#include "hexsender.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void refreshPorts();
    void browseFile();
    void sendHexFile();
    void stopTransfer();
    void appendLog(const QString &message);
    void updateProgress(int current, int total);
    void transferFinished();
    void transferFailed(const QString &error);
    void setupDeviceComboBox();


private:
    void disconnectHexSenderConnections();
    void connectHexSenderConnections();
    void finalizeTransfer(bool success, const QString &message);

    QStringList first_messsage  { "CCCC4567890123456789","CCCC567890123456789"};

    Ui::MainWindow *ui;
    HexSender *hexSender;
    QString currentFilePath;
    QStringList fileLines;
    int currentDeviceId = -100;
    QQueue<int> deviceQueue;
    bool transferInProgress = false;
    QMap<int, bool> deviceStatusMap;
};

#endif // MAINWINDOW_H
