#include "hexsender.h"
#include <QTextStream>
#include <QDebug>
#include <QThread>
#include <QElapsedTimer>

HexSender::HexSender(const QString &portName, const QString &fileName, const QStringList &lines, int deviceId, QObject *parent)
    : QObject(parent), m_portName(portName),m_fileName(fileName), m_lines(lines), m_deviceId(deviceId), m_currentLine(0)
{
    // Настройка последовательного порта
    m_serialPort.setPortName    (m_portName);
    m_serialPort.setBaudRate    (QSerialPort::Baud115200    );
    m_serialPort.setDataBits    (QSerialPort::Data8         );
    m_serialPort.setParity      (QSerialPort::NoParity      );
    m_serialPort.setStopBits    (QSerialPort::OneStop       );
    m_serialPort.setFlowControl (QSerialPort::NoFlowControl );

    // Чтение HEX файла
    // m_file.setFileName( m_fileName );
    // if (  m_file.exists() && !m_file.open(QIODevice::ReadOnly | QIODevice::Text) ) {
    //     emit transferFailed(tr("Ошибка открытия файла %1").arg(m_fileName));
    //     return;
    // }

    // QTextStream in(&m_file);

    // while (!in.atEnd()) {
    //     m_lines.append(in.readLine().trimmed());
    // }
    // m_file.close();

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &HexSender::processNextLine);
}

HexSender::~HexSender()
{

    m_lines.clear();
    m_errorFlag = false;

    if (m_serialPort.isOpen()) {
        m_serialPort.close();
    }
    if(m_timer){
        delete m_timer;
    }
}

void HexSender::startTransfer()
{

    if (!m_serialPort.open(QIODevice::ReadWrite)) {
        emit transferFailed(tr("Ошибка открытия port %1: %2").arg(m_portName).arg(m_serialPort.errorString()));
        return;
    }

    m_currentLine = 0;
    m_errorFlag = false;
    m_abortRequested = false;
    m_startFlag = 0;
    m_endFlag = 0;


    //emit messageLogged(tr("Начало передачи:  %1 сообщений ").arg(m_lines.size()));
    m_timer->start(10); // Начальная задержка 10 мс
}

QString HexSender::byteToHex(uint8_t byte) const
{
    return QString("%1").arg(byte, 2, 16, QLatin1Char('0')).toUpper();
}

bool HexSender::sendToComPort(QSerialPort& port, const QByteArray& data, QString& response)
{
    int retryCount = 0;
    response.clear();

    while (retryCount < MAX_RETRIES) {
        // Устанавливаем режим передачи (RTS HIGH)
        port.setRequestToSend(true);
        QThread::msleep(PRE_TX_DELAY);

        // Отправка данных
        qint64 bytesWritten = port.write(data);
        if (bytesWritten == -1) {
            emit messageLogged("Ошибка отправки данных на COM port: " + port.errorString());
            retryCount++;
            continue;
        }

        if (!port.waitForBytesWritten(RESPONSE_TIMEOUT)) {
            emit messageLogged("Время ожидания записи");
            retryCount++;
            continue;
        }

        port.flush();
        QThread::msleep(POST_TX_DELAY);
        port.setRequestToSend(false);

        // Логирование отправленных данных
        // QString sentMsg = "Отправлено: ";
        // for (auto byte : data) {
        //     sentMsg += byteToHex(static_cast<uint8_t>(byte)) + " ";
        // }
        // emit messageLogged(sentMsg);

        // Ожидание ответа
        QByteArray responseData;
        QElapsedTimer timer;
        timer.start();

        while (timer.elapsed() < RESPONSE_TIMEOUT) {
            if (port.waitForReadyRead(50)) {
                QByteArray chunk = port.readAll();
                responseData.append(chunk);

                QString currentResponse = QString::fromLatin1(responseData);

                // Проверка ответов
                if (currentResponse.contains("ER")) {
                    emit messageLogged("Ошибка приёма: " + currentResponse);
                    response = currentResponse;
                    // m_counteMessage++; --?
                    // m_currentLine++; --?
                    return false;
                }
                else if (currentResponse.contains("CV")) {
                    emit messageLogged("Совпадение весий прошивки");
                    m_errorFlag = true;
                    response = currentResponse;
                    m_counteMessage=0;
                    return false;
                }
                else if (currentResponse.contains("Ok")) {
                    //emit messageLogged("Приём: " + currentResponse);
                    response = currentResponse;
                    m_counteMessage++;
                    return true;
                }
                else if (currentResponse.contains("Sz")) {
                    emit messageLogged("Размер прошивки велик");
                    m_errorFlag = true;
                    response = currentResponse;
                    m_counteMessage=0;
                    return false;
                }
                else if (currentResponse.contains("END")) {
                    emit messageLogged("Загрузка зваершена");
                    m_endFlag  =1;
                    m_counteMessage=0;
                    return true;
                }

                //emit messageLogged("Принято: " + currentResponse);
            }
        }

        if (m_errorFlag) {
            return false;
        }

        //emit messageLogged("Время ожидания ответа истекло");
        retryCount++;
    }

    return false;
}

void HexSender::sendMessage(const QByteArray &data, char counter, char endChar)
{
    char crc = calculateCrc8(data);
    QByteArray message = data;
    message.append(crc);
    message.append(counter);
    message.append(endChar);


    QString response;
    bool success = sendToComPort(m_serialPort, message, response);

    if (!success) {
        m_timer->stop();
        if (m_errorFlag) {
            emit transferFailed("Соответствие версий");
        } else {
            emit transferFailed("Ошибка приёма " + response);//ошибка ошибка
        }

        return;
    }

    //emit messageLogged(QString("Отправлено строка %1/%2").arg(m_currentLine+1).arg(m_lines.size()));
    if(m_currentLine < m_lines.size()){
        m_currentLine++;
    }

    emit progressUpdated(m_currentLine, m_lines.size());
}

void HexSender::stopTransfer()
{
    m_abortRequested = true;
    m_timer->stop();
    if (m_serialPort.isOpen()) {
        m_serialPort.close();
    }
    emit transferFailed("Передача прервана пользователем");
}

void HexSender::processNextLine()
{
    if (m_abortRequested) {
        return;
    }

    if (m_endFlag ) {
        m_endFlag   = 0;
        m_timer->stop();
        emit deviceStatusUpdated(m_deviceId, true);
        emit transferCompleted();
        emit messageLogged("Передача успешно завершена");
        return;
    }

    const QString &line = m_lines.at(m_currentLine);
    if (line.isEmpty()) {
        if(m_currentLine < m_lines.size()){
            m_currentLine++;
        }

        emit progressUpdated(m_currentLine, m_lines.size());
        return;
    }

    // Обработка специальных строк HEX файла
    if (line.length() > 35) {
        QString hexData = line.mid(9, 32);
        QByteArray data = QByteArray::fromHex(hexData.toLatin1()).left(16);
        sendMessage(data, m_counteMessage, '|');
    }
    else if (line == ":020000040801F1"){//line.startsWith(":02") && line.mid(8, 1) == "4" && !m_startFlag  ){

        QString sizeFirmware = QString::number( m_lines.size(),16);

        if(sizeFirmware.size()<4){
            if(sizeFirmware.size()<3){
                if(sizeFirmware.size()<2){
                    if(sizeFirmware.size()<1){
                        sizeFirmware.push_front( '0' );
                    }
                    sizeFirmware.push_front( '0' );
                }
                sizeFirmware.push_front( '0' );
            }
            sizeFirmware.push_front( '0' );
        }else{
            sizeFirmware.clear();
            sizeFirmware.append("FFFF");
        }

        QByteArray  data {};
        switch (m_deviceId) {
        case (-1):
            data.append(QByteArray::fromHex("CCCC"));
            break;
        case 0:
            data.append(QByteArray::fromHex("0001"));
            break;
        case 1:
            data.append(QByteArray::fromHex("0002"));
            break;
        case 2:
            data.append(QByteArray::fromHex("0004"));
            break;
        case 3:
            data.append(QByteArray::fromHex("0008"));
            break;
        case 4:
            data.append(QByteArray::fromHex("0010"));
            break;
        case 5:
            data.append(QByteArray::fromHex("0020"));
            break;
        case 6:
            data.append(QByteArray::fromHex("0040"));
            break;
        case 7:
            data.append(QByteArray::fromHex("0080"));
            break;
        case 8:
            data.append(QByteArray::fromHex("0100"));
            break;
        case 9:
            data.append(QByteArray::fromHex("0200"));
            break;
        case 10:
            data.append(QByteArray::fromHex("0400"));
            break;
        case 11:
            data.append(QByteArray::fromHex("0800"));
            break;
        case 12:
            data.append(QByteArray::fromHex("1000"));
            break;
        case 13:
            data.append(QByteArray::fromHex("2000"));
            break;
        case 14:
            data.append(QByteArray::fromHex("4000"));
            break;
        case 15:
            data.append(QByteArray::fromHex("8000"));
            break;
        default:
            data.append(QByteArray::fromHex("0000"));
            break;
        }
        data.append( QByteArray::fromHex(sizeFirmware.toLocal8Bit()) + m_fileName.mid(m_fileName.size()-8,4).toLocal8Bit() );
        data.append( QByteArray::fromHex("000000000000000000") );

        emit messageLogged(sizeFirmware + m_fileName.mid(m_fileName.size()-8,4) + QString::number(m_deviceId) );


            sendMessage(data.left(16),m_counteMessage, '{');
        m_startFlag  =1;

    }
    else if (line.startsWith (":00000001FF")) {
        //numb size vers

        QString sizeFirmware = QString::number( m_lines.size(),16);

        if(sizeFirmware.size()<4){
            if(sizeFirmware.size()<3){
                if(sizeFirmware.size()<2){
                    if(sizeFirmware.size()<1){
                        sizeFirmware.push_front( '0' );
                    }
                    sizeFirmware.push_front( '0' );
                }
                sizeFirmware.push_front( '0' );
            }
            sizeFirmware.push_front( '0' );
        }else{
            sizeFirmware.clear();
            sizeFirmware.append("FFFF");
        }

        QByteArray  data {};
        switch (m_deviceId) {
        case (-1):
            data.append(QByteArray::fromHex("CCCC"));
            break;
        case 0:
            data.append(QByteArray::fromHex("0001"));
            break;
        case 1:
            data.append(QByteArray::fromHex("0002"));
            break;
        case 2:
            data.append(QByteArray::fromHex("0004"));
            break;
        case 3:
            data.append(QByteArray::fromHex("0008"));
            break;
        case 4:
            data.append(QByteArray::fromHex("0010"));
            break;
        case 5:
            data.append(QByteArray::fromHex("0020"));
            break;
        case 6:
            data.append(QByteArray::fromHex("0040"));
            break;
        case 7:
            data.append(QByteArray::fromHex("0080"));
            break;
        case 8:
            data.append(QByteArray::fromHex("0100"));
            break;
        case 9:
            data.append(QByteArray::fromHex("0200"));
            break;
        case 10:
            data.append(QByteArray::fromHex("0400"));
            break;
        case 11:
            data.append(QByteArray::fromHex("0800"));
            break;
        case 12:
            data.append(QByteArray::fromHex("1000"));
            break;
        case 13:
            data.append(QByteArray::fromHex("2000"));
            break;
        case 14:
            data.append(QByteArray::fromHex("4000"));
            break;
        case 15:
            data.append(QByteArray::fromHex("8000"));
            break;
        default:
            data.append(QByteArray::fromHex("0000"));
            break;
        }
        data.append( QByteArray::fromHex(sizeFirmware.toLocal8Bit()) + m_fileName.mid(m_fileName.size()-8,4).toLocal8Bit() );
        data.append( QByteArray::fromHex("000000000000000000") );

        emit messageLogged(sizeFirmware + m_fileName.mid(m_fileName.size()-8,4) + QString::number(m_deviceId) );

        sendMessage( data.left(16), m_counteMessage, '}');
        m_startFlag =0;
    }
    else  {

        if(line.startsWith("CCCC")){//start massage


            QString hexData = line;

            QByteArray data = QByteArray::fromHex(hexData.toLatin1()).left(16);
            data.append( QByteArray::fromHex("000000000000000000") );

            sendMessage(data.left(16),m_counteMessage, '{');
        }else{

        if(m_currentLine <= m_lines.size()){
            m_currentLine++;
        }
        emit progressUpdated(m_currentLine, m_lines.size());
        }
    }
}

char HexSender::calculateCrc8(const QByteArray &data)
{
    char crc = 0xFF;
    for (char byte : data) {
        crc = Crc8Table[static_cast<quint8>(crc ^ byte)];
    }
    return crc;
}
