#ifndef UNITS_H
#define UNITS_H

#include <QString>
#include <QtMath>

// Ток для показа: до 1000 пА - в пА, дальше - в нА. Число и единицы отдельно
// (число выводится в поле постоянной ширины, единицы рядом - не скачут).
inline void formatCurrentParts(double pa, QString& number, QString& unit)
{
    if(qAbs(pa) >= 1000.0)
    {
        number = QString::number(pa / 1000.0, 'f', 3);
        unit = "нА";
    }
    else
    {
        number = QString::number(pa, 'f', qAbs(pa) < 1.0 ? 4 : 3);
        unit = "пА";
    }
}

inline QString formatCurrent(double pa)
{
    QString n, u;
    formatCurrentParts(pa, n, u);
    return n + " " + u;
}


// Предел диапазона для справки: 3 значащие цифры, пА / нА / мкА, десятичная запятая.
// Диапазон токов [lo, hi] (lo < 0 < hi): "±X" при равных по модулю пределах, иначе "−X … +Y".
inline QString formatLimitValue(double pa)
{
    const double a = qAbs(pa);
    QString unit = "пА";
    double v = a;
    if(a >= 1e6) { v = a / 1e6; unit = "мкА"; }
    else if(a >= 1e3) { v = a / 1e3; unit = "нА"; }
    return QString::number(v, 'g', 3).replace('.', ',') + " " + unit;
}

inline QString formatRangeLimits(double loPA, double hiPA)
{
    if(qAbs(qAbs(loPA) - qAbs(hiPA)) <= 0.005 * qAbs(hiPA))
    {
        return "±" + formatLimitValue(hiPA);
    }
    return "−" + formatLimitValue(loPA) + " … +" + formatLimitValue(hiPA);
}

#endif // UNITS_H
