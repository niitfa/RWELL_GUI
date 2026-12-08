#ifndef WIDGETSENSIVITY_H
#define WIDGETSENSIVITY_H

#include <QWidget>
#include <QFont>
#include <QPushButton>
#include "rwell_client.h"

namespace Ui {
class WidgetSensivity;
}

class WidgetSensivity : public QWidget
{
    Q_OBJECT

public:
    explicit WidgetSensivity(QWidget *parent = nullptr);
    ~WidgetSensivity();
    void setClient(RWELLClient*);
    void setSensivity(uint8_t);
    // справка под кнопками: пределы измеряемого тока на диапазонах
    void setLimitsText(const QString& text);
private slots:
    void on_pushButton_sensivityLow_clicked();
    void on_pushButton_sensivityHigh_clicked();

    void on_pushButton_sensivityMedium_clicked();

private:
    class QLabel* labelLimits = nullptr;
    void setEnabledStyle(QPushButton*);
    void setDisabledStyle(QPushButton*);

    void setLowButtonEnabled();
    void setLowButtonDisabled();
    void setMediumButtonEnabled();
    void setMediumButtonDisabled();
    void setHighButtonEnabled();
    void setHighButtonDisabled();
private:
    Ui::WidgetSensivity *ui;
    QFont buttonsFont;
    uint8_t lastSensivity = 1; // 0 - low, 1 - high
    RWELLClient* client = nullptr;
};

#endif // WIDGETSENSIVITY_H
