#ifndef WIDGETVOLTAGE_H
#define WIDGETVOLTAGE_H

#include <QWidget>
#include <QFont>
#include <QTimer>
#include <QElapsedTimer>
#include <QVector>
#include <QPair>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include "rwell_client.h"

namespace Ui {
class WidgetVoltage;
}

class WidgetVoltage : public QWidget
{
    Q_OBJECT

public:
    explicit WidgetVoltage(QWidget *parent = nullptr);
    ~WidgetVoltage();
    void setClient(RWELLClient*);
    int getInputVoltage();
    // измеренное напряжение, модуль, В (на RWELL ВН только отрицательное)
    int measuredVoltage();
    int targetVoltage() const { return regTarget; }
    bool regulationActive() const { return regActive; }
    // остановить подгонку (обрыв связи, блокировка окна)
    void abortRegulation(const QString& reason);
    bool hvEnabled() const { return hvOn; }
    // после подключения прибор включён с уставкой 0 - кнопка в состоянии "включено"
    void resetHVState(bool on);
    // после переподключения: подать прежнее напряжение (модуль, В) с подгонкой
    void restoreVoltage(int volts);
signals:
    void regulationMessage(const QString& text);
private slots:
    void on_pushButton_changeVoltage_clicked();
    void regulationTick();
    void onHVToggle();
    void onWorkButtonClicked();
    void setServiceMode(bool on);

private:
    Ui::WidgetVoltage *ui;
    QFont buttonsFont;
    RWELLClient* client = nullptr;

    // подгонка напряжения по измеренному значению (как в RSCAN DOSE)
    void startRegulation(int target);
    void stopRegulation(const QString& message, int kind = 0, const QString& buttonText = QString());
    void applySetpoint(int volts);
    void setRegulationButton(int kind, const QString& text, const QString& tooltip);
    void setNormalButton();
    void showStatus(const QString& text);

    enum RegulationParams {
        kMaxCorrections = 3,       // сколько раз можно поправить уставку после первого задания
        kMaxStepVolts = 50,        // за один проход уставка меняется не более чем на это
        kSettleWindowMs = 2500,    // установившимся считается напряжение, не менявшееся в течение этого окна
        kSettleMinMs = 3000,       // не оценивать раньше, чем через это время после смены уставки
        kSettleTimeoutMs = 30000,  // если не установилось - оценить как есть
        kMinSecantStepVolts = 8,   // секущую считаем только при таком изменении уставки (иначе шум)
        kMaxVoltage = 500,
        kMinVoltage = 30,          // ненулевое напряжение не ниже этого по модулю (если не снята галочка)
        kWorkVoltage = 500         // рабочее напряжение (модуль) - кнопка "Подать высокое"
    };
    QPushButton* buttonWork = nullptr;   // рабочий режим: 0 / −500 В одной кнопкой
    QCheckBox* checkService = nullptr;   // сервисный режим: ручная установка
    void setZeroVoltage();
    void updateWorkButton();
    QCheckBox* checkMinVoltage = nullptr;
    QTimer* regTimer = nullptr;
    bool regActive = false;
    int regTarget = 0;
    int regPass = 0;
    int regSetpoint = 0;
    int regLastMessage = -1;
    QVector<QPair<qint64,int> > regFrames; // (время с момента смены уставки, |измеренное|)
    QVector<int> regSet, regMeas;          // пары (уставка, измеренное) по проходам
    QElapsedTimer regClock;
    int regButtonGeneration = 0;
    QLabel* labelStatus = nullptr;
    QPushButton* buttonHV = nullptr;
    bool hvOn = true;
    void drawHVButton();
    // отключение источника ВН при уставке 0. В RWELL реле пока нет - заглушка
    void switchOffSourceAtZero();
};

#endif // WIDGETVOLTAGE_H
