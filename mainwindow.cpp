#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QDateTime>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , hexSender(nullptr)
{
    ui->setupUi(this);

    // Настройка интерфейса
    ui->progressBar->setRange(0, 100);
    ui->progressBar->setValue(0);
    ui->progressLabel->setText(" ");

    refreshPorts();
    setupDeviceComboBox();

    // Подключение сигналов к слотам
    connect(ui->refreshPortsButton, &QPushButton::clicked, this, &MainWindow::refreshPorts);
    connect(ui->browseButton, &QPushButton::clicked, this, &MainWindow::browseFile);
    connect(ui->startButton, &QPushButton::clicked, this, &MainWindow::sendHexFile);
    connect(ui->stopButton, &QPushButton::clicked, this, &MainWindow::stopTransfer);
}

MainWindow::~MainWindow()
{
    if(!fileLines.empty()){
        fileLines.clear();
    }

    delete ui;
    if (hexSender) {
        delete hexSender;
    }
}
void MainWindow::setupDeviceComboBox()
{
    ui->deviceComboBox->clear();
    ui->deviceComboBox->addItem("Все устройства", -1);
    for (int i = 0; i < 16; ++i) {
        ui->deviceComboBox->addItem(QString("устройство № %1").arg(i), i);

    }
}

void MainWindow::stopTransfer()
{
    if (hexSender) {
        deviceQueue.clear();
        hexSender->stopTransfer();
        transferInProgress = false;



        ui->browseButton->setEnabled(true);
        ui->deviceComboBox->setEnabled(true);
        ui->refreshPortsButton->setEnabled(true);
        ui->comPortComboBox->setEnabled(true);
        ui->filePathLineEdit->setEnabled(true);
        ui->startButton->setEnabled(true);
        ui->stopButton->setEnabled(false);

        appendLog("Передача прервана пользователем");
        ui->progressLabel->setText("Передача прервана пользователем");
    }
}


void MainWindow::refreshPorts()
{
    ui->comPortComboBox->clear();
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &port : ports) {
        ui->comPortComboBox->addItem(port.portName());
    }

    if (ports.isEmpty()) {
        appendLog("Не найдены COM ports!");
    } else {
        if(ports.size()<2){
            appendLog(QString("Найден %1 COM port").arg(ports.size()));
        }else{
            appendLog(QString("Найденые %1 COM ports").arg(ports.size()));
        }

    }
}

void MainWindow::browseFile()
{
    QString fileName = QFileDialog::getOpenFileName(this,
                                                    tr("Выбор HEX файла прошивки"), "", tr("HEX Files (*.hex *.ihx);;All Files (*)"));

    if (!fileName.isEmpty()) {
        //  currentFilePath = fileName;
        ui->filePathLineEdit->setText(fileName);
        appendLog("DS: " + fileName);
    }
}

void MainWindow::sendHexFile()
{

    currentFilePath = ui->filePathLineEdit->text(); // Получаем путь из поля ввода

    if (currentFilePath.contains('"') ){
        currentFilePath.remove(QRegularExpression("[\"]"));
    }

    if (currentFilePath.contains(' ') ){
        currentFilePath.remove(QRegularExpression("[ ]"));
    }


    if (!currentFilePath.contains(".hex") /*|| !currentFilePath.contains(".ihx")*/){
        QMessageBox::warning(this, "Ошибка", "Выберите пожалуйста HEX !!! файл прошивки!");
        return;
    }

    if (currentFilePath.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Выберите пожалуйста HEX файл прошивки!");
        return;
    }

    if(!QFile::exists(currentFilePath)){   // проверка валидности файла
        QMessageBox::warning(this, "Ошибка", "Не корректный файл или путь!");
        return;
    }

    if (ui->comPortComboBox->currentText().isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Выберите пожалуйста COM port!");
        return;
    }



    int selectedDevice = ui->deviceComboBox->currentData().toInt();

    deviceQueue.clear();

    if (selectedDevice == -1) {

        for (int i = 0; i < 16; ++i) {
            deviceQueue.enqueue(i);
        }

    } else {

        deviceQueue.enqueue(selectedDevice);
    }

    if (hexSender) {
        delete hexSender;
    }




    // Чтение HEX файла
    if(!fileLines.empty()){
        fileLines.clear();
    }
    QFile m_file ( currentFilePath );

     if (  m_file.exists() && !m_file.open(QIODevice::ReadOnly | QIODevice::Text) ) {
         emit transferFailed(tr("Ошибка открытия файла %1").arg(currentFilePath));
         return;
     }
     QTextStream in(&m_file);
     while (!in.atEnd()) {
         fileLines.append(in.readLine().trimmed());
     }
     m_file.close();

    ///*** \ ***///
    ///
    ///
    ///
    ///
    ///
    ///
    ///     заполнить строки изначально?
    ///  и отправлять не файл а строки в hex sendler
    ///
    ///
    ///
    ///  что даст? : отправка строки и записью сдвига времени ожидания буутлоадера
    ///
    ///
    ///   first_messsage = ??? ??? ???
    ///
    ///
    ///
    currentDeviceId = -1;
    ///
    if ( currentDeviceId == -1){

        ui->progressLabel->setText(( " Начало передачи... " ));
        appendLog(( " Начало передачи... " ));
        hexSender = new HexSender(ui->comPortComboBox->currentText(), currentFilePath, first_messsage, 99, this); //     supermassage

        connectHexSenderConnections();

        ui->browseButton->setEnabled(false);
        ui->deviceComboBox->setEnabled(false);
        ui->refreshPortsButton->setEnabled(false);
        ui->comPortComboBox->setEnabled(false);
        ui->filePathLineEdit->setEnabled(false);
        ui->startButton->setEnabled(false);
        ui->stopButton->setEnabled(true);
        ui->progressBar->setValue(0);

        hexSender->startTransfer();

    }else{

        currentDeviceId= deviceQueue.takeFirst();

        ui->progressLabel->setText(QString("Начало передачи... %1" ).arg(currentDeviceId));

        appendLog(QString("Начало передачи... %1" ).arg(currentDeviceId));

        hexSender = new HexSender(ui->comPortComboBox->currentText(), currentFilePath, fileLines, currentDeviceId, this);//m_fileLines

        connectHexSenderConnections();

        ui->browseButton->setEnabled(false);
        ui->deviceComboBox->setEnabled(false);
        ui->refreshPortsButton->setEnabled(false);
        ui->comPortComboBox->setEnabled(false);
        ui->filePathLineEdit->setEnabled(false);
        ui->startButton->setEnabled(false);
        ui->stopButton->setEnabled(true);
        ui->progressBar->setValue(0);

        hexSender->startTransfer();

    }
}

void MainWindow::appendLog(const QString &message)
{
    ui->logTextEdit->append(QDateTime::currentDateTime().toString("[hh:mm:ss] ") + message);
}

void MainWindow::updateProgress(int current, int total)
{
    if (total > 0) {
        int percent = (current * 100) / total;
        ui->progressBar->setValue(percent);
        ui->progressLabel->setText(QString("Отправка прошивки на устройство № %4  ( %1/%2 ) ")
                                       .arg(current)
                                       .arg(total)
                                       .arg(currentDeviceId)
                                   );////-------------------------------------------------------------------------------
    }
}

void MainWindow::transferFinished()
{

    if(!deviceQueue.isEmpty()){

        disconnectHexSenderConnections();
        appendLog(QString("Передача завершена!  %1" ).arg(currentDeviceId));
        ui->progressLabel->setText(QString("Передача завершена!  %1" ).arg(currentDeviceId));

        currentDeviceId= deviceQueue.takeFirst();

        ui->progressBar->setValue(0);
        ui->progressLabel->setText(QString("Начало передачи... %1" ).arg(currentDeviceId));
        appendLog(QString("Начало передачи...  %1" ).arg(currentDeviceId));


        hexSender = new HexSender(ui->comPortComboBox->currentText(), currentFilePath, fileLines, currentDeviceId, this);

        connectHexSenderConnections();

        hexSender->startTransfer();

    }else{

        //deviceQueue.clear();
        ui->browseButton->setEnabled(true);
        ui->deviceComboBox->setEnabled(true);
        ui->refreshPortsButton->setEnabled(true);
        ui->comPortComboBox->setEnabled(true);
        ui->filePathLineEdit->setEnabled(true);
        ui->startButton->setEnabled(true);
        ui->stopButton->setEnabled(false);

        ui->progressLabel->setText(QString("Передача завершена! " ));
        appendLog(QString("Передача завершена! " ));
        QMessageBox::information(this, "успешно", "Отправка прошивки успешно завершена!");
    }
}

void MainWindow::transferFailed(const QString &error)
{


    if(!deviceQueue.isEmpty()){

        disconnectHexSenderConnections();

        ui->progressLabel->setText(QString("Не удалось выполнить передачу! %1" ).arg(currentDeviceId));
        appendLog(QString("Не удалось выполнить передачу! %1").arg(currentDeviceId));
        appendLog(QString("Ошибка: " + error + " %1" ).arg(currentDeviceId));

        currentDeviceId= deviceQueue.takeFirst();

        ui->progressBar->setValue(0);
        ui->progressLabel->setText(QString("Начало передачи... %1" ).arg(currentDeviceId));
        appendLog(QString("Начало передачи...  %1" ).arg(currentDeviceId));


        hexSender = new HexSender(ui->comPortComboBox->currentText(), currentFilePath, fileLines, currentDeviceId, this);

        connectHexSenderConnections();

        hexSender->startTransfer();

    }else{

        //deviceQueue.clear();
        ui->browseButton->setEnabled(true);
        ui->deviceComboBox->setEnabled(true);
        ui->refreshPortsButton->setEnabled(true);
        ui->comPortComboBox->setEnabled(true);
        ui->filePathLineEdit->setEnabled(true);
        ui->startButton->setEnabled(true);
        ui->stopButton->setEnabled(false);

        ui->progressLabel->setText(QString("Не удалось выполнить передачу!" ));
        appendLog(QString("Не удалось выполнить передачу!"));
        appendLog(QString("Ошибка: " + error ));

        if (error.contains("Соответствие версий")) {
            QMessageBox::critical(this, "Соответствие версий",
                                  "Устройство сообщит о совпадении версий. Пожалуйста, выберите другое программное обеспечение.");

        } else {
            if(error.contains("Передача прервана пользователем")){
                QMessageBox::critical(this, "Не удалось выполнить передачу!", "Передача прервана пользователем");
            }else{
                if (error.contains("Ошибка открытия port")){
                    QMessageBox::critical(this, "Ошибка открытия port!", QString("Ошибка открытия port %1" ).arg(ui->comPortComboBox->currentText()) );
                    ui->progressLabel->setText(QString("Ошибка открытия port!" ));
                    appendLog(QString("Ошибка открытия port %1" ).arg(ui->comPortComboBox->currentText()) );
                }else{
                    if(error.contains("Размер прошивки велик")){
                        QMessageBox::critical(this, "Не удалось выполнить передачу!", "Размер прошивки велик");
                    }else{
                        QMessageBox::critical(this, "Не удалось выполнить передачу!", "Нет ответа устройства");
                    }
                }


            }

        }
    }
}

void MainWindow::disconnectHexSenderConnections()
{
    disconnect(hexSender, nullptr, this, nullptr);
    delete hexSender;
    hexSender = nullptr;
}

void MainWindow::connectHexSenderConnections()
{
    connect(hexSender, &HexSender::messageLogged, this, &MainWindow::appendLog);
    connect(hexSender, &HexSender::progressUpdated, this, &MainWindow::updateProgress);
    connect(hexSender, &HexSender::transferCompleted, this, &MainWindow::transferFinished);
    connect(hexSender, &HexSender::transferFailed, this, &MainWindow::transferFailed);

}


