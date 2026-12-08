#ifndef WIDGETDEVICESETTINGS_H
#define WIDGETDEVICESETTINGS_H

#include <QWidget>
#include "rwellcalibration.h"

class QCheckBox;
class QLineEdit;
class QSpinBox;

// Раздел окна настроек "Измерение": редко меняемые параметры, которые раньше были на вкладке "Ток (сервис)":
// инверсия знака тока, пределы насыщения АЦП, длительности замеров на вкладке "Активность".
// Значения применяются сразу (хранятся в RWELLCalibration).
class WidgetDeviceSettings : public QWidget
{
    Q_OBJECT
public:
    explicit WidgetDeviceSettings(RWELLCalibration* calibration, QWidget* parent = nullptr);
    void refresh();

signals:
    void calibrationChanged();
    void timesChanged();

private:
    void applyAdc();
    RWELLCalibration* calib;
    QCheckBox* checkInvert;
    QLineEdit* editAdcNeg;
    QLineEdit* editAdcPos;
    QSpinBox* spinBackgroundTime;
    QSpinBox* spinMeasureTime;
    QSpinBox* spinAutoDown;
    QCheckBox* checkAutoReconnect;
    QCheckBox* checkRestoreHV;
};

#endif // WIDGETDEVICESETTINGS_H
