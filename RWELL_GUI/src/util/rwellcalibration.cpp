#include "rwellcalibration.h"
#include "settings.h"
#include <QSettings>
#include <QtMath>
#include <QDateTime>

namespace {
const char* kGroup = "Calibration";
const char* kLegacyName = "Старая калибровка";
}

RWELLCalibration::RWELLCalibration()
{
    for(int i = 0; i < kRanges; i++)
    {
        kArr[i] = 0;
        bgArr[i] = 0;
        bgOk[i] = false;
    }
}

QString RWELLCalibration::rangeName(int range)
{
    switch(range)
    {
    case 0: return "Узкий";
    case 1: return "Средний";
    case 2: return "Широкий";
    }
    return "?";
}

void RWELLCalibration::load()
{
    QSettings s;
    s.beginGroup(kGroup);
    const bool exists = s.contains("k_0");
    if(exists)
    {
        for(int i = 0; i < kRanges; i++)
        {
            kArr[i] = s.value(QString("k_%1").arg(i), 0.0).toDouble();
        }
        legacyK = s.value("kFromLegacy", false).toBool();
        for(int i = 0; i < kRanges; i++)
        {
            // фон в пА по чувствительностям (ключи версии 1.3; старые "ноль" и фон не переносятся)
            bgArr[i] = s.value(QString("bgpa_%1").arg(i), 0.0).toDouble();
            bgOk[i] = s.value(QString("bgpaOk_%1").arg(i), false).toBool();
            bgWhen[i] = s.value(QString("bgpaWhen_%1").arg(i)).toString();
        }
        bgTimeSec = s.value("backgroundTimeSec", 60).toInt();
        measTimeSec = s.value("measureTimeSec", 10).toInt();
        nuclides.clear();
        const int n = s.beginReadArray("nuclides");
        for(int i = 0; i < n; i++)
        {
            s.setArrayIndex(i);
            Nuclide nu;
            nu.name = s.value("name").toString();
            nu.sensitivity = s.value("S", 0.0).toDouble();
            if(!nu.name.isEmpty())
            {
                nuclides.push_back(nu);
            }
        }
        s.endArray();
        current = s.value("currentNuclide", 0).toInt();
    }
    gasRefOk = s.value("gasRefOk", false).toBool();
    gasP = s.value("gasRefP", 0.0).toDouble();
    gasT = s.value("gasRefT", 0.0).toDouble();
    gasNote = s.value("gasRefNote").toString();
    gasAvgSec = s.value("gasAverageSec", 60).toInt();
    adcNeg = s.value("adcNegLimit", -316360).toInt();
    adcPos = s.value("adcPosLimit", 316360).toInt();
    autoDown = qBound(0.3, s.value("autoDownFraction", 0.80).toDouble(), 0.9);
    bool migrateSign = false;
    if(s.contains("invertSign"))
    {
        invert = s.value("invertSign", true).toBool();
    }
    else
    {
        // до версии 1.5.3 знак не инвертировался: ток от источника был отрицательным.
        // Теперь по умолчанию инверсия; фон, измеренный в старом знаке, переворачивается.
        invert = true;
        migrateSign = exists;
    }
    s.endGroup();
    if(migrateSign)
    {
        for(int i = 0; i < kRanges; i++)
        {
            bgArr[i] = -bgArr[i];
        }
        save();
    }

    if(!exists)
    {
        // первый запуск: k пересчитываются из старых Бк/отсч. (k[А/отсч.] = Бк/отсч. * 1e-18) - как начальные,
        // ток при этом условный, k нужно откалибровать по источнику тока.
        const double bqHigh = Settings::get(Settings::Key::BqPerCountHigh, Settings::Section::Main).toString().toDouble();
        const double bqMed  = Settings::get(Settings::Key::BqPerCountMedium, Settings::Section::Main).toString().toDouble();
        const double bqLow  = Settings::get(Settings::Key::BqPerCountLow, Settings::Section::Main).toString().toDouble();
        kArr[0] = bqHigh * 1e-18;
        kArr[1] = bqMed * 1e-18;
        kArr[2] = bqLow * 1e-18;
        legacyK = true;
        nuclides.clear();
        current = 0;
    }
    // "Старая калибровка" (S = 1 пА/МБк, активность в старых Бк/отсч.) больше не используется - убираем
    bool changed = !exists;
    for(int i = nuclides.size() - 1; i >= 0; i--)
    {
        if(nuclides[i].name == kLegacyName)
        {
            nuclides.remove(i);
            if(current >= i && current > 0) current--;
            changed = true;
        }
    }
    if(nuclides.isEmpty())
    {
        const char* names[] = {"Tc-99m", "F-18", "Ga-68", "I-131", "I-123", "Lu-177", "In-111", "Tl-201"};
        for(const char* nm : names)
        {
            nuclides.push_back(Nuclide(nm, 0.0));
        }
        current = 0;
        changed = true;
    }
    current = qBound(0, current, nuclides.size() - 1);
    if(changed)
    {
        save();
    }
}

void RWELLCalibration::save() const
{
    QSettings s;
    s.beginGroup(kGroup);
    for(int i = 0; i < kRanges; i++)
    {
        s.setValue(QString("k_%1").arg(i), kArr[i]);
    }
    s.setValue("kFromLegacy", legacyK);
    for(int i = 0; i < kRanges; i++)
    {
        s.setValue(QString("bgpa_%1").arg(i), bgArr[i]);
        s.setValue(QString("bgpaOk_%1").arg(i), bgOk[i]);
        s.setValue(QString("bgpaWhen_%1").arg(i), bgWhen[i]);
    }
    s.setValue("backgroundTimeSec", bgTimeSec);
    s.setValue("measureTimeSec", measTimeSec);
    s.beginWriteArray("nuclides", nuclides.size());
    for(int i = 0; i < nuclides.size(); i++)
    {
        s.setArrayIndex(i);
        s.setValue("name", nuclides[i].name);
        s.setValue("S", nuclides[i].sensitivity);
    }
    s.endArray();
    s.setValue("currentNuclide", current);
    s.setValue("gasRefOk", gasRefOk);
    s.setValue("gasRefP", gasP);
    s.setValue("gasRefT", gasT);
    s.setValue("gasRefNote", gasNote);
    s.setValue("gasAverageSec", gasAvgSec);
    s.setValue("adcNegLimit", adcNeg);
    s.setValue("adcPosLimit", adcPos);
    s.setValue("autoDownFraction", autoDown);
    s.setValue("invertSign", invert);
    s.endGroup();
    s.sync();
}

double RWELLCalibration::k(int range) const
{
    return (range >= 0 && range < kRanges) ? kArr[range] : 0.0;
}

void RWELLCalibration::setK(int range, double value)
{
    if(range >= 0 && range < kRanges)
    {
        kArr[range] = value;
        legacyK = false;
        save();
    }
}

void RWELLCalibration::scaleRange(int range, double factor)
{
    if(range >= 0 && range < kRanges && factor > 0)
    {
        kArr[range] *= factor;
        bgArr[range] *= factor; // фон измерен в пА со старым k
        legacyK = false;
        save();
    }
}

double RWELLCalibration::currentPA(int range, double counts) const
{
    return (invert ? -1.0 : 1.0) * k(range) * counts * 1e12;
}

void RWELLCalibration::setInvertSign(bool on)
{
    if(on == invert)
    {
        return;
    }
    invert = on;
    // фон хранится в пА в принятом знаке - переворачиваем вместе со знаком
    for(int i = 0; i < kRanges; i++)
    {
        bgArr[i] = -bgArr[i];
    }
    save();
}

double RWELLCalibration::backgroundPA(int range) const
{
    return (range >= 0 && range < kRanges) ? bgArr[range] : 0.0;
}

bool RWELLCalibration::backgroundMeasured(int range) const
{
    return (range >= 0 && range < kRanges) ? bgOk[range] : false;
}

bool RWELLCalibration::backgroundMeasuredAll() const
{
    for(int i = 0; i < kRanges; i++)
    {
        if(!bgOk[i]) return false;
    }
    return true;
}

void RWELLCalibration::setBackgroundPA(int range, double pa)
{
    if(range >= 0 && range < kRanges)
    {
        bgArr[range] = pa;
        bgOk[range] = true;
        bgWhen[range] = QDateTime::currentDateTime().toString("dd.MM.yyyy hh:mm");
        save();
    }
}

void RWELLCalibration::resetBackground()
{
    for(int i = 0; i < kRanges; i++)
    {
        bgArr[i] = 0;
        bgOk[i] = false;
        bgWhen[i].clear();
    }
    save();
}

void RWELLCalibration::resetBackground(int range)
{
    if(range >= 0 && range < kRanges)
    {
        bgArr[range] = 0;
        bgOk[range] = false;
        bgWhen[range].clear();
        save();
    }
}

QString RWELLCalibration::backgroundWhen(int range) const
{
    return (range >= 0 && range < kRanges) ? bgWhen[range] : QString();
}

void RWELLCalibration::setBackgroundTimeSec(int s)
{
    bgTimeSec = qBound(6, s, 3600);
    save();
}

void RWELLCalibration::setMeasureTimeSec(int s)
{
    measTimeSec = qBound(1, s, 3600);
    save();
}

void RWELLCalibration::setCurrentNuclide(int i)
{
    if(i >= 0 && i < nuclides.size())
    {
        current = i;
        save();
    }
}

void RWELLCalibration::setNuclideSensitivity(int i, double s)
{
    if(i >= 0 && i < nuclides.size())
    {
        nuclides[i].sensitivity = s;
        save();
    }
}

int RWELLCalibration::addNuclide(const QString &name, double s)
{
    for(int i = 0; i < nuclides.size(); i++)
    {
        if(nuclides[i].name.compare(name, Qt::CaseInsensitive) == 0)
        {
            return i;
        }
    }
    nuclides.push_back(Nuclide(name, s));
    save();
    return nuclides.size() - 1;
}

double RWELLCalibration::currentS() const
{
    return nuclides.isEmpty() ? 0.0 : nuclides[current].sensitivity;
}

QString RWELLCalibration::currentNuclideName() const
{
    return nuclides.isEmpty() ? QString() : nuclides[current].name;
}

bool RWELLCalibration::activityMBq(double currentPA, bool subtractBackground, double &mbq) const
{
    const double s = currentS();
    if(s <= 0)
    {
        mbq = 0;
        return false;
    }
    const double i = currentPA - ((subtractBackground && backgroundMeasured(activeRange)) ? backgroundPA(activeRange) : 0.0);
    mbq = i / s;
    return true;
}

double RWELLCalibration::bqPerCountEquivalent(int range) const
{
    const double s = currentS();
    if(s <= 0)
    {
        return 0;
    }
    return k(range) * 1e12 / s * 1e6;
}

void RWELLCalibration::setGasReference(double pAt, double tC, const QString &note)
{
    gasP = pAt;
    gasT = tC;
    gasNote = note;
    gasRefOk = true;
    save();
}

void RWELLCalibration::resetGasReference()
{
    gasRefOk = false;
    gasNote.clear();
    save();
}

void RWELLCalibration::setGasAverageSec(int sec)
{
    gasAvgSec = qBound(1, sec, 3600);
    save();
}

void RWELLCalibration::setAdcLimits(int neg, int pos)
{
    if(neg < 0 && pos > 0)
    {
        adcNeg = neg;
        adcPos = pos;
        save();
    }
}

double RWELLCalibration::adcFraction(double code) const
{
    if(code >= 0)
    {
        return adcPos > 0 ? code / adcPos : 0.0;
    }
    return adcNeg < 0 ? code / adcNeg : 0.0;
}

void RWELLCalibration::setAutoDownFraction(double f)
{
    autoDown = qBound(0.3, f, 0.9);
    save();
}

bool RWELLCalibration::adcOverload(int code) const
{
    return adcFraction(code) >= 0.95;
}
