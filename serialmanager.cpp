#include "serialmanager.h"
#include <QRegularExpression>
#include <QTimer>
#include <QSerialPortInfo>
#include <QDebug>

SerialManager::SerialManager(QObject *parent) : QObject(parent)
{
    // REMOVED: m_serial = new QSerialPort(this); <-- We don't need this because m_serial is not a pointer

    // --- AUTO-DETECT ARDUINO PORT ---
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : infos) {
        // Look for common Arduino manufacturer names or just grab the first valid port
        if (info.description().contains("Arduino") || info.manufacturer().contains("Arduino")) {
            m_serial.setPortName(info.portName()); // Changed -> to .
            qDebug() << "Auto-detected Arduino on port:" << info.portName();
            break;
        }
    }

    // If auto-detect fails (some clones don't say "Arduino"), fallback to manual
    if (m_serial.portName().isEmpty()) { // Changed -> to .
        qDebug() << "Auto-detect failed. Falling back to default port.";
        m_serial.setPortName("COM3"); // Changed -> to .
    }

    m_serial.setBaudRate(QSerialPort::Baud115200); // Changed -> to .

    // (Optional) You might want to also set DataBits, Parity, StopBits, etc. here
    // just like you do in connectPort() to be completely safe.

    if (m_serial.open(QIODevice::ReadWrite)) { // Changed -> to .
        m_connected = true;
        qDebug() << "Serial port opened successfully!";
    } else {
        m_connected = false;
        qDebug() << "Failed to open serial port:" << m_serial.errorString(); // Changed -> to .
    }

    // IMPORTANT: Don't forget to wire up your Qt signals for reading data and catching errors!
    connect(&m_serial, &QSerialPort::readyRead, this, &SerialManager::onReadyRead);
    connect(&m_serial, &QSerialPort::errorOccurred, this, &SerialManager::onErrorOccurred);
}
void SerialManager::connectPort(const QString &portName, int baudRate)
{
    if (m_serial.isOpen())
        m_serial.close();

    // Do NOT set m_connected = true here!
    // We wait until the open() command actually succeeds.

    m_serial.setPortName(portName);
    m_serial.setBaudRate(baudRate);
    m_serial.setDataBits(QSerialPort::Data8);
    m_serial.setParity(QSerialPort::NoParity);
    m_serial.setStopBits(QSerialPort::OneStop);
    m_serial.setFlowControl(QSerialPort::NoFlowControl);

    if (!m_serial.open(QIODevice::ReadWrite)) {
        m_connected = false; // Ensure it's false if open fails
        emit logMessage(QString("Failed to open %1: %2")
                            .arg(portName, m_serial.errorString()));
        emit connectedChanged();
        return;
    }

    // Success! Now we set it to true.
    m_connected = true;
    emit logMessage(QString("Connected to %1").arg(portName));
    emit connectedChanged();
}

void SerialManager::disconnectPort()
{
    if (m_serial.isOpen())
        m_serial.close();

    m_connected = false;
    m_buffer.clear();
    emit connectedChanged();
    emit logMessage("Serial disconnected");

}

void SerialManager::sendServo1(int degrees)
{
    if (!m_serial.isOpen())
        return;

    degrees = qBound(0, degrees, 180);
    const QByteArray msg = QByteArray("S1:") + QByteArray::number(degrees) + '\n';
    m_serial.write(msg);
    emit logMessage(QString("TX: %1").arg(QString::fromUtf8(msg).trimmed()));
}

void SerialManager::sendServo2(int degrees)
{
    if (!m_serial.isOpen())
        return;

    degrees = qBound(0, degrees, 180);
    const QByteArray msg = QByteArray("S2:") + QByteArray::number(degrees) + '\n';
    m_serial.write(msg);
    emit logMessage(QString("TX: %1").arg(QString::fromUtf8(msg).trimmed()));
}

void SerialManager::onReadyRead()
{
    m_buffer += m_serial.readAll();

    while (true) {
        int idx = m_buffer.indexOf('\n');
        if (idx < 0)
            break;

        QByteArray line = m_buffer.left(idx).trimmed();
        m_buffer.remove(0, idx + 1);

        if (!line.isEmpty())
            parseLine(line);
    }
}

void SerialManager::parseLine(const QByteArray &line)
{
    emit logMessage(QString("RX: %1").arg(QString::fromUtf8(line)));

    if (line.startsWith("POT:")) {
        bool ok = false;
        int value = line.mid(4).toInt(&ok);
        if (ok) {
            value = qBound(0, value, 1023);
            if (value != m_potValue) {
                m_potValue = value;
                emit potValueChanged();
            }
        }
    }
}

void SerialManager::onErrorOccurred(QSerialPort::SerialPortError error)
{
    // Ignore NoError
    if (error == QSerialPort::NoError) return;

    // ResourceError is the one triggered when you pull the USB cable
    if (error == QSerialPort::ResourceError ||
        error == QSerialPort::DeviceNotFoundError ||
        error == QSerialPort::PermissionError)
    {
        emit logMessage("Hardware Error: Arduino unplugged.");

        // This resets m_connected to false and notifies QML
        disconnectPort();

        // Start the retry timer to look for the Arduino again in 3 seconds
        QTimer::singleShot(3000, this, [this]() {
            connectPort(m_serial.portName(), m_serial.baudRate());
        });
    }
}
