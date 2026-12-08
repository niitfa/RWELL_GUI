#ifndef SCANSESSIONFILE_H
#define SCANSESSIONFILE_H

#include <QVector>
#include <QFile>
#include <QDir>
#include <QTime>
#include <QDate>

class ScanSessionFile
{
    QString filepath;
    QFile* file = nullptr;

    // special - title
    double BqPerCount   = 1;
    double noiseMBq     = 0;

    // special - regular
    int         id                      = 0;
    int         rawActivityCount        = 0;
    double      rawActivityMBq          = 0;
    double      noiselessActivityMBq    = 0;
    uint8_t     sensitivity             = 0;
    uint16_t    voltage                 = 0;
    uint8_t     voltagePolarity         = 0;
    bool        adcOverload             = false;
    QString     fullPath;
    double      pressureAt              = 0;
    double      temperature             = 0;
    int         pressureRaw             = 0;
    int         temperatureRaw          = 0;

    // двухступенчатая калибровка
    double      currentPA               = 0;
    double      backgroundPA            = 0;
    double      kAmpPerCount            = 0;
    QString     nuclideName;
    double      nuclideS                = 0;
    int         hvTarget                = 0;
    double      ptRatio                 = 0;
    double      ptDevPercent            = 0;
    QString     linkState               = "ok";
    QString     linkEvent;

    QString filename = "rwell";
public:
    ScanSessionFile();
    ~ScanSessionFile();

    bool start();
    void update();
    void stop();

    void setFilename(QString);

    // title
    void setBqPerCount(double BqPerCount);
    void setNoiseMBq(double noiseMBq);

    // regular
    void setID(int id);
    void setRawActivityCount(int cnt);
    void setRawActivityMBq(double MBq);
    void setNoiselessActivityMBq(double MBq);
    void setSensitivity(uint8_t sensitivity);
    void setVoltage(uint16_t voltage);
    void setVoltagePolarity(uint8_t polarity);
    // код АЦП выше 95 % предела насыщения - показания неверны
    void setOverload(bool on) { adcOverload = on; }
    // полный путь текущего (последнего) файла записи
    QString currentFilePath() const { return fullPath; }
    void setPressure(double pressureAt);
    void setTemperature(double temperature);
    void setRawPressure(int pressureRaw);
    void setRawTemperature(int temperatureRaw);
    void setCalibration(double currentPA, double backgroundPA, double kAmpPerCount,
                        const QString& nuclide, double nuclideS, int hvTarget);
    void setGas(double ptRatio, double ptDevPercent);
    // состояние связи для строки: ok, settling (установление после разрыва), restored N s (первая строка после разрыва)
    void setLink(const QString& state) { linkState = state; }
    // событие - дописывается к состоянию в ближайшей записанной строке (через "; ")
    void addLinkEvent(const QString& ev) { linkEvent = ev; }
private:
    QString getFolderPath();
    QString createCurrentTimeStr();
    QString QStringFromInt(int num, int numMinimumLength);
    void printHeadText(QFile* f);
    void printValuesDescription(QFile* f);
    void printReqularData(QFile* f);
    QString getTimeStringFile();
    QString getDateStringFile();

};

#endif // SCANSESSIONFILE_H
