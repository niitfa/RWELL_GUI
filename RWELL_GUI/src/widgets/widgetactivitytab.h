#ifndef WIDGETACTIVITYTAB_H
#define WIDGETACTIVITYTAB_H

#include <QWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>
#include <QElapsedTimer>
#include <QVector>
#include <QPair>
#include "rwellcalibration.h"
#include "timedaverage.h"
#include "settledetector.h"
#include <QStringList>
#include <QDateTime>

// Вкладка "Активность" для пользователя: нуклид и его коэффициент, замер фона,
// текущая активность и замер активности. С током пользователь не работает.
// Фон меряется автоматически на всех трёх чувствительностях (ПО само их переключает).
class WidgetActivityTab : public QWidget
{
    Q_OBJECT
public:
    explicit WidgetActivityTab(RWELLCalibration* calibration, QWidget* parent = nullptr);

    // кадр: чувствительность, ток без сглаживания (пА) - для замеров; активность для показа (МБк, уже сглаженная)
    void onFrame(int range, double rawCurrentPA, bool rangeSettling, bool activityValid, double shownActivityMBq);
    void stopAll(const QString& reason);
    bool isBusy() const;
    bool isBackgroundRunning() const { return bgRunning; }
    // карточка с текущей активностью (крупно) - размещается в левой колонке окна
    QWidget* activityPanel() const { return panel; }

    static QString formatActivity(double mbq, int digits = 4);
    static void formatActivityParts(double mbq, int digits, QString& number, QString& unit);

public slots:
    void refreshBackground();
    // сделать нуклид текущим (с вкладки «Нуклид по T½»); если его нет в списке - предложить добавить
    void selectNuclideByName(const QString& name);
    void refreshTimes();
    // дополнительная строка под активностью (связь, прогрев после перерыва питания)
    void setLinkNote(const QString& note, bool clearValue = false);

signals:
    void nuclideChanged();
    void backgroundChanged();
    // переключить чувствительность прибора (код: High = 0, Medium = 1, Low = 2)
    void requestRange(int range);
    // идёт замер фона - ручное переключение чувствительности блокируется
    void backgroundBusy(bool busy);

protected:
    // время подгонки общее для вкладок «Активность» и «Ток» - при показе вкладки перечитывается
    void showEvent(class QShowEvent* e) override;

private slots:
    void onNuclideSelected(int index);
    void onAddNuclide();
    void onSensitivityEdited();
    void onBackgroundClicked();
    void onBackgroundReset();
    void onMeasureClicked();
    void onFitSClicked();

private:
    void fillNuclides();
    void setButtonRunning(QPushButton* b, bool running, const QString& idleText);
    void finishBackground(bool ok, const QString& message);
    void finishFit(bool ok, const QString& message);
    QString backgroundButtonText() const;
    QString measureButtonText() const;

    RWELLCalibration* calib;
    QComboBox* comboNuclide;
    QPushButton* buttonAddNuclide;
    QLineEdit* editS;
    QLineEdit* editRefA;       // эталонная активность, МБк
    class QDateTimeEdit* dateRef = nullptr;  // на какой момент указана активность эталона
    QLabel* labelRefInfo = nullptr;          // период полураспада, по которому пересчитывается эталон
    // эталон запоминается для каждого нуклида: активность, дата, введённый вручную T½
    void loadRefSource();
    void saveRefSource();
    double refHalfLifeSec() const;   // из библиотеки или введённый вручную; 0 - неизвестен
    void updateRefInfo();
    QDateTime fitStartWall;          // начало накопления (для пересчёта активности эталона)
    QDateTime fitRefWhen;
    double fitHalfLife = 0;          // с; 0 - без учёта распада
    QPushButton* buttonFitS;
    // расчёт коэффициента по эталону: ток за вычетом фона, накопленный за время замера
    TimedAverage fitAvg;
    int fitRange = -1;
    double fitRef = 0;
    QProgressBar* progressFit = nullptr;
    class QSpinBox* spinFit = nullptr;   // время накопления, с (QSettings Fit/seconds)
    QPushButton* buttonBackground;
    QPushButton* buttonBackgroundReset;
    QLabel* labelBackground;
    class QFrame* panel = nullptr;
    QLabel* labelPanelNuclide = nullptr;
    bool panelGBq = false;   // активность в карточке - в ГБк
    QLabel* labelActivity;
    QLabel* labelActivityUnit;
    QLabel* labelActivityNote;
    QPushButton* buttonMeasure;
    QLabel* labelResult;
    QProgressBar* progress;     // ход замера активности
    QProgressBar* progressBg;   // ход замера фона (в строке фона)
    QLabel* labelBgMsg;         // итог/ошибка замера фона

    // замер фона по всем чувствительностям
    bool bgRunning = false;
    QVector<int> bgQueue;      // чувствительности, которые осталось измерить
    int bgRange = -1;          // текущая измеряемая
    int bgOriginalRange = -1;  // вернуть после замера
    bool bgOnRange = false;    // прибор уже переключился на bgRange
    QElapsedTimer bgRangeClock;
    qint64 bgLastRequestMs = 0;
    QElapsedTimer bgWrongClock;
    SettleDetector settle;     // ожидание успокоения после переключения
    bool bgMeasuring = false;  // сигнал успокоился, идёт накопление
    QStringList bgNotSettled;
    QElapsedTimer bgTotalClock;
    int bgPerRangeMs = 20000;
    double bgSum = 0;
    int bgCount = 0;

    TimedAverage measAvg;      // активность, МБк
    int lastRange = -1;
    QString linkNote;
};

#endif // WIDGETACTIVITYTAB_H
