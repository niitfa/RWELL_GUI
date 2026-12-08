#ifndef RWELLCALIBRATION_H
#define RWELLCALIBRATION_H

#include <QString>
#include <QStringList>
#include <QVector>

// Двухступенчатая калибровка RWELL:
//   ток:        I [пА] = k[диап] * N * 1e12 - Iфон[диап],  k в А/отсч., Iфон - фон без источника, пА
//   активность: A [МБк] = I / S[нуклид],                    S в пА/МБк
// Хранится в QSettings, группа "Calibration".
class RWELLCalibration
{
public:
    // индекс диапазона = код чувствительности прибора (High = 0, Medium = 1, Low = 2)
    static const int kRanges = 3;

    struct Nuclide
    {
        QString name;
        double sensitivity;       // S, пА/МБк; 0 - не задан
        Nuclide(const QString& n = QString(), double s = 0.0) : name(n), sensitivity(s) {}
    };

    RWELLCalibration();

    void load();
    void save() const;

    // ток
    double k(int range) const;                // А/отсч.
    void setK(int range, double value);
    // подгонка по эталонному току: k и фон этой чувствительности умножаются на factor
    void scaleRange(int range, double factor);
    bool kFromLegacy() const { return legacyK; } // k пересчитаны из старых Бк/отсч.
    // ток без вычета фона, пА
    double currentPA(int range, double counts) const;
    // инверсия знака: ВН на камере отрицательное, код АЦП от источника отрицательный -
    // ток, фон и активность показываются положительными
    bool invertSign() const { return invert; }
    void setInvertSign(bool on);

    // фон без источника (пА) для каждой чувствительности: фон помещения + утечка + уход нуля электроники
    double backgroundPA(int range) const;
    bool backgroundMeasured(int range) const;
    bool backgroundMeasuredAll() const;
    QString backgroundWhen(int range) const;   // когда измерен (дата, время)
    void setBackgroundPA(int range, double pa);
    void resetBackground();
    void resetBackground(int range);
    // текущая чувствительность (для расчёта активности)
    void setActiveRange(int range) { activeRange = range; }
    int activeRangeIndex() const { return activeRange; }
    // длительности замеров, с
    int backgroundTimeSec() const { return bgTimeSec; }
    void setBackgroundTimeSec(int s);
    int measureTimeSec() const { return measTimeSec; }
    void setMeasureTimeSec(int s);

    // нуклиды
    int nuclideCount() const { return nuclides.size(); }
    const Nuclide& nuclide(int i) const { return nuclides[i]; }
    int currentNuclide() const { return current; }
    void setCurrentNuclide(int i);
    void setNuclideSensitivity(int i, double s);
    int addNuclide(const QString& name, double s);
    double currentS() const;
    QString currentNuclideName() const;

    // активность, МБк; false если S не задан
    bool activityMBq(double currentPA, bool subtractBackground, double& mbq) const;
    // эквивалент старого коэффициента Бк/отсч. для журнала
    double bqPerCountEquivalent(int range) const;

    static QString rangeName(int range);

    // пределы насыщения АЦП, отсч. (аналоговая часть упирается раньше цифровой шкалы ±8 388 607)
    int adcNegLimit() const { return adcNeg; }
    int adcPosLimit() const { return adcPos; }
    void setAdcLimits(int neg, int pos);
    // код выше 95 % предела своего знака
    bool adcOverload(int code) const;
    // автовыбор диапазона: переход на более чувствительный, когда ток там займёт меньше этой доли предела
    double autoDownFraction() const { return autoDown; }
    void setAutoDownFraction(double f);
    // доля предела своего знака (0..1+)
    double adcFraction(double code) const;

    // масса газа в герметичной камере ~ P/T. Опорное значение - при первоначальной заправке.
    // P в ат, t в °C; P/T в ат/К
    static double ptRatio(double pAt, double tC) { return (tC + 273.15) > 0 ? pAt / (tC + 273.15) : 0.0; }
    bool gasReferenceSet() const { return gasRefOk; }
    double gasRefP() const { return gasP; }
    double gasRefT() const { return gasT; }
    QString gasRefNote() const { return gasNote; }
    double gasRefPT() const { return ptRatio(gasP, gasT); }
    void setGasReference(double pAt, double tC, const QString& note);
    void resetGasReference();
    int gasAverageSec() const { return gasAvgSec; }
    void setGasAverageSec(int sec);

private:
    double kArr[kRanges];
    bool legacyK = false;
    double bgArr[kRanges];
    bool bgOk[kRanges];
    QString bgWhen[kRanges];
    int activeRange = 1;
    int bgTimeSec = 60;
    int measTimeSec = 10;
    QVector<Nuclide> nuclides;
    int current = 0;
    bool gasRefOk = false;
    double gasP = 0;
    double gasT = 0;
    QString gasNote;
    int gasAvgSec = 60;
    bool invert = true;
    int adcNeg = -316360;
    int adcPos = 316360;
    double autoDown = 0.80;
};

#endif // RWELLCALIBRATION_H
