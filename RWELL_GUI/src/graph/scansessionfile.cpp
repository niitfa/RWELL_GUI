#include "scansessionfile.h"
#include <QDate>
#include <QDir>
#include <QStandardPaths>
#include <QTime>
#include <QtMath>
#include <QTextStream>
#include <iostream>
#include "rwell_client.h"

ScanSessionFile::ScanSessionFile()
{
}

ScanSessionFile::~ScanSessionFile()
{
}

bool ScanSessionFile::start()
{
    // create filepath
    this->filepath = this->getFolderPath();

    // open file, check if opened
    QString fname = this->filename;
    if(!fname.endsWith(".csv", Qt::CaseInsensitive))
    {
        fname += ".csv"; // в окне расширение подписано рядом с полем имени
    }

    // check dir existing
    QDir dir;

    if(!dir.exists(this->filepath))
        dir.mkpath(this->filepath);

    fullPath = this->filepath + fname;
    file = new QFile(fullPath);
    if(file->open(QIODevice::ReadWrite))
    {
        printHeadText(file);
        printValuesDescription(this->file);
        return true;
    }
    return false;
}

void ScanSessionFile::update()
{
    if(this->file)
    {
        printReqularData(this->file);
    }
}

void ScanSessionFile::stop()
{
    // clear
    this->file->close();
    delete this->file;
    this->file = nullptr;
}

void ScanSessionFile::setFilename(QString filename)
{
    this->filename = filename;
}

void ScanSessionFile::setBqPerCount(double BqPerCount)
{
    this->BqPerCount = BqPerCount;
}

void ScanSessionFile::setNoiseMBq(double noiseMBq)
{
    this->noiseMBq = noiseMBq;
}

void ScanSessionFile::setID(int id)
{
    this->id = id;
}

void ScanSessionFile::setRawActivityCount(int cnt)
{
    this->rawActivityCount = cnt;
}

void ScanSessionFile::setRawActivityMBq(double MBq)
{
    this->rawActivityMBq = MBq;
}

void ScanSessionFile::setNoiselessActivityMBq(double MBq)
{
    this->noiselessActivityMBq = MBq;
}

void ScanSessionFile::setSensitivity(uint8_t sensitivity)
{
    this->sensitivity = sensitivity;
}

void ScanSessionFile::setVoltage(uint16_t voltage)
{
    this->voltage = voltage;
}

void ScanSessionFile::setCalibration(double currentPA, double backgroundPA, double kAmpPerCount,
                                     const QString &nuclide, double nuclideS, int hvTarget)
{
    this->currentPA = currentPA;
    this->backgroundPA = backgroundPA;
    this->kAmpPerCount = kAmpPerCount;
    this->nuclideName = nuclide;
    this->nuclideS = nuclideS;
    this->hvTarget = hvTarget;
}

void ScanSessionFile::setGas(double ptRatio, double ptDevPercent)
{
    this->ptRatio = ptRatio;
    this->ptDevPercent = ptDevPercent;
}

void ScanSessionFile::setVoltagePolarity(uint8_t polarity)
{
    this->voltagePolarity = polarity;
}

void ScanSessionFile::setPressure(double pressureAt)
{
    this->pressureAt = pressureAt;
}

void ScanSessionFile::setTemperature(double temperature)
{
    this->temperature = temperature;
}

void ScanSessionFile::setRawPressure(int pressureRaw)
{
    this->pressureRaw = pressureRaw;
}

void ScanSessionFile::setRawTemperature(int temperatureRaw)
{
    this->temperatureRaw = temperatureRaw;
}

// private
QString ScanSessionFile::getFolderPath()
{
    // журналы - на рабочий стол, в папку RWELL_SESSIONS (не зависит от папки, из которой запущена программа);
    // рабочий стол берётся из настроек системы (в KDE на русском это может быть «Рабочий стол»)
    QString path = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if(path.isEmpty())
    {
        path = QDir::homePath();
    }
    path += "/RWELL_SESSIONS/" + this->createCurrentTimeStr() + "/";
    return path;
}

QString ScanSessionFile::createCurrentTimeStr()
{
    QDate date = QDate::currentDate();
    QTime time = QTime::currentTime();

    QString str;
    str += this->QStringFromInt(date.year(), 4);
    str += "-";
    str += this->QStringFromInt(date.month(), 2);
    str += "-";
    str += this->QStringFromInt(date.day(), 2);
    str += "-";
    str += this->QStringFromInt(time.hour(), 2);
    str += "-";
    str += this->QStringFromInt(time.minute(), 2);
    str += "-";
    str += this->QStringFromInt(time.second(), 2);
    return str;
}

QString ScanSessionFile::QStringFromInt(int num, int numMinimumLength)
{
    if(numMinimumLength)
    {
        int numCopy = num;
        int numLength = 1;
        while((numCopy /= 10)) { numLength++; }
        numLength = qMax(numLength, numMinimumLength);

        QString res;
        int div = static_cast<int>(qPow(10, numLength - 1));
        for(int i = 0; i < numLength; i++)
        {
            int digit = num / div;
            res += QString::number(digit);
            num %= div;
            div /= 10;
        }
        return res;
    }
    return QString::number(num);
}

void ScanSessionFile::printHeadText(QFile* f)
{
    QTextStream stream(f);
    // UTF-8 с BOM: русские названия нуклидов правильно открываются в Excel и на Windows
    stream.setCodec("UTF-8");
    stream.setGenerateByteOrderMark(true);
    stream << "Date," <<  getDateStringFile() << endl;
    stream << "Time," <<  getTimeStringFile() << endl;
    stream << "Background (MBq)," <<  QString::number(noiseMBq) << endl;
    stream << "Voltage (V)," <<  QString::number(voltage) << endl;
    stream << "Polarity," << "-" << endl; // на RWELL высокое только отрицательное

    QString senseStr;
    if(sensitivity == static_cast<uint8_t>(RWELLSensitivity::High)) senseStr = "narrow";
    if(sensitivity == static_cast<uint8_t>(RWELLSensitivity::Medium)) senseStr = "medium";
    if(sensitivity == static_cast<uint8_t>(RWELLSensitivity::Low)) senseStr = "wide";
    stream << "Range," << senseStr << endl;
    stream << endl;

}

void ScanSessionFile::printValuesDescription(QFile *f)
{
    QTextStream stream(f);
    stream.setCodec("UTF-8");
    stream <<
            "Time," <<
            "Date," <<
            "ID," <<
            "Activity (count)," <<
            "Activity (MBq)," <<
            "Activity no BG (MBq)," <<
            "Voltage (V)," <<
            "Pressure (at)," <<
            "Temperature (celc)," <<
            "Raw pressure (count)," <<
            "Raw temperature (count)," <<
            "Polarity," <<
            "Range," <<
            "Current (pA)," <<
            "Background (pA)," <<
            "k (A/count)," <<
            "Nuclide," <<
            "S (pA/MBq)," <<
            "HV target (V)," <<
            "P/T avg (at/K)," <<
            "P/T dev from filling (%)," <<
            "ADC overload," <<
            "Link" << endl;
}

void ScanSessionFile::printReqularData(QFile *f)
{
    QTextStream stream(f);
    stream.setCodec("UTF-8");

    QString senseStr;
    if(sensitivity == static_cast<uint8_t>(RWELLSensitivity::High)) senseStr = "narrow";
    if(sensitivity == static_cast<uint8_t>(RWELLSensitivity::Medium)) senseStr = "medium";
    if(sensitivity == static_cast<uint8_t>(RWELLSensitivity::Low)) senseStr = "wide";
    // заполнение строки
    stream <<
              getTimeStringFile() << "," <<
              getDateStringFile() << "," <<
              QString::number(id) << "," <<
              QString::number(rawActivityCount) << "," <<
              QString::number(rawActivityMBq, 'g', 7) << "," <<
              QString::number(noiselessActivityMBq, 'g', 7) << "," <<
              QString::number(voltage) << "," <<
              QString::number(pressureAt, 'f', 3) << "," <<
              QString::number(temperature, 'f', 2) << "," <<
              QString::number(pressureRaw) << "," <<
              QString::number(temperatureRaw) << "," <<
              "-" << "," <<
              senseStr << "," <<
              QString::number(currentPA, 'g', 7) << "," <<
              QString::number(backgroundPA, 'g', 7) << "," <<
              QString::number(kAmpPerCount, 'g', 7) << "," <<
              nuclideName << "," <<
              QString::number(nuclideS, 'g', 7) << "," <<
              QString::number(hvTarget) << "," <<
              QString::number(ptRatio, 'g', 8) << "," <<
              QString::number(ptDevPercent, 'f', 4) << "," <<
              (adcOverload ? "1" : "0") << "," <<
              (linkEvent.isEmpty() ? linkState : linkState + "; " + linkEvent) << endl;
    linkEvent.clear();
}

QString ScanSessionFile::getTimeStringFile()
{
    QTime time = QTime::currentTime();

    QString str;
    str += this->QStringFromInt(time.hour(), 2);
    str += ":";
    str += this->QStringFromInt(time.minute(), 2);
    str += ":";
    str += this->QStringFromInt(time.second(), 2);
    str += ".";
    str += this->QStringFromInt(time.msec(), 3);
    return str;
}

QString ScanSessionFile::getDateStringFile()
{
    QDate date = QDate::currentDate();

    QString str;
    str += this->QStringFromInt(date.day(), 2);
    str += ".";
    str += this->QStringFromInt(date.month(), 2);
    str += ".";
    str += this->QStringFromInt(date.year(), 4);
    return str;
}
