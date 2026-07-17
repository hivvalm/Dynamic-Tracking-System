#pragma once

#include <QObject>
#include <QSerialPort>

class SerialManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int potValue READ potValue NOTIFY potValueChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)

public:
    explicit SerialManager(QObject *parent = nullptr);

    int potValue() const { return m_potValue; }
    bool connected() const { return m_connected; }

    Q_INVOKABLE void connectPort(const QString &portName = "/dev/ttyUSB0", int baudRate = 115200);
    Q_INVOKABLE void disconnectPort();
    Q_INVOKABLE void sendServo1(int degrees);
    Q_INVOKABLE void sendServo2(int degrees);

signals:
    void potValueChanged();
    void connectedChanged();
    void logMessage(const QString &msg);

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    void parseLine(const QByteArray &line);

    QSerialPort m_serial;
    QByteArray m_buffer;

    int m_potValue = 512;
    bool m_connected = false;
};
