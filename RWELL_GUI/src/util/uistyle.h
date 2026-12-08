#ifndef UISTYLE_H
#define UISTYLE_H

#include <QString>
#include <QFont>
#include <QProxyStyle>
#include <QApplication>
#include <QStyleOption>
#include <QPalette>
#include <QToolTip>
#include <QColor>

// Единый вид окна: одни и те же цвета, скругления, размеры шрифтов и кнопок во всех блоках.
//   карточка (блок)      - фон 250, рамка 1 пикс. 205, скругление 10
//   основная кнопка      - синяя, скругление 6, высота 28
//   обычная кнопка       - светло-серая с рамкой, скругление 6, высота 28
//   поле ввода / список  - белое, рамка 190, скругление 5, высота 28
//   заголовок блока      - 15 пикс., тёмно-серый; подписи - 14 пикс.; пояснения - 12 пикс., серые
namespace UiStyle
{
// Отступы и промежутки раскладок - одинаковые на любом рабочем столе. Без этого они берутся из темы
// системы (в KDE Breeze - другие, чем в Fusion), и блоки в колонках разъезжаются на несколько пикселей.
// Поля раскладки окна - 11 пикс., вложенных - 9, промежутки - 6 (как в Fusion, под эти значения выверена вёрстка).
class FixedLayoutStyle : public QProxyStyle
{
public:
    explicit FixedLayoutStyle(QStyle* base) : QProxyStyle(base) {}
    int pixelMetric(PixelMetric m, const QStyleOption* o = nullptr, const QWidget* w = nullptr) const override
    {
        switch(m)
        {
        case PM_LayoutLeftMargin:
        case PM_LayoutRightMargin:
        case PM_LayoutTopMargin:
        case PM_LayoutBottomMargin:
            return (w && w->isWindow()) ? 11 : 9;
        case PM_LayoutHorizontalSpacing:
        case PM_LayoutVerticalSpacing:
            return 6;
        default:
            return QProxyStyle::pixelMetric(m, o, w);
        }
    }
    int layoutSpacing(QSizePolicy::ControlType, QSizePolicy::ControlType, Qt::Orientation,
                      const QStyleOption* = nullptr, const QWidget* = nullptr) const override
    {
        return 6;
    }
};

// ставит FixedLayoutStyle поверх текущей темы (вид кнопок и полей остаётся системным); вызывать до создания окон
inline void applyFixedLayoutStyle()
{
    if(!dynamic_cast<FixedLayoutStyle*>(QApplication::style()))
    {
        QApplication::setStyle(new FixedLayoutStyle(QApplication::style()));
    }
}

// цвета
inline QString textColor()      { return "rgb(45,55,75)"; }
inline QString textMuted()      { return "rgb(120,120,120)"; }
inline QString textDisabled()   { return "rgb(160,160,160)"; }
inline QString accent()         { return "rgb(60,120,230)"; }
inline QString channelColor(int ch) { return ch == 0 ? "rgb(0,102,0)" : "rgb(238,0,0)"; } // как линии на графике

// шрифты
inline QFont font(int px, bool bold = false)
{
    QFont f;
    f.setFamily("Inter");
    f.setPixelSize(px);
    f.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    return f;
}
inline QFont titleFont()   { return font(15); }
inline QFont textFont()    { return font(14); }
inline QFont captionFont() { return font(12); }
inline QFont valueFont()   { return font(28, true); }

const int kRadius = 10;        // карточки
const int kControlHeight = 28; // кнопки и поля
// окно настроек: ширина колонки подписей и полей - одинаковая во всех разделах
const int kSettingsLabelWidth = 150;
const int kSettingsFieldWidth = 110;

// карточка: для QFrame
inline QString card(const QString& selector = "QFrame")
{
    return " " + selector + " { background-color: rgb(250,250,250); border: 1px solid rgb(205,205,205); border-radius: 10px; }"
           " " + selector + ":disabled { background-color: rgb(250,250,250); }";
}

// основная (синяя) кнопка
inline QString primaryButton()
{
    return "QPushButton { border: 1px solid rgb(50,100,210); border-radius: 6px; background-color: rgb(60,120,230);"
           " color: white; padding: 0px 12px; min-height: 26px; }"
           "QPushButton:hover { background-color: rgb(45,105,215); }"
           "QPushButton:pressed { background-color: rgb(30,80,170); }"
           "QPushButton:disabled { border-color: rgb(205,205,205); background-color: rgb(215,215,215); color: white; }";
}

// обычная (серая) кнопка
inline QString secondaryButton()
{
    return "QPushButton { border: 1px solid rgb(190,190,190); border-radius: 6px; background-color: rgb(238,238,238);"
           " color: rgb(45,55,75); padding: 0px 12px; min-height: 26px; }"
           "QPushButton:hover { background-color: rgb(226,230,238); }"
           "QPushButton:pressed { background-color: rgb(210,214,222); }"
           "QPushButton:disabled { border-color: rgb(215,215,215); background-color: rgb(245,245,245); color: rgb(175,175,175); }";
}

// кнопка-переключатель (чувствительность, полярность): выбранная - синяя, остальные - серые
inline QString toggleButton(bool selected)
{
    return selected ? primaryButton() : secondaryButton();
}

// квадратная кнопка с иконкой (подключение, настройки); active - нажатое состояние
inline QString iconButton(bool active = false)
{
    return QString("QPushButton { border: 1px solid rgb(190,190,190); border-radius: 6px; background-color: %1;"
                   " padding: 0px; min-width: 26px; max-width: 26px; min-height: 26px; max-height: 26px; }"
                   "QPushButton:hover { background-color: rgb(226,230,238); }"
                   "QPushButton:pressed { background-color: rgb(210,214,222); }")
            .arg(active ? "rgb(200,212,235)" : "rgb(238,238,238)");
}

// выбранный вариант, который сделан неактивной кнопкой (чувствительность в RWELL): остаётся синим
inline QString selectedDisabledButton()
{
    return primaryButton() +
           "QPushButton:disabled { border-color: rgb(50,100,210); background-color: rgb(60,120,230); color: white; }";
}

// подпись без рамки и фона (внутри карточки)
inline QString label(const QString& color = textColor())
{
    return "border: none; background: transparent; color: " + color + ";";
}

// переключатель-кружок (QRadioButton); не в общем стиле - индикатор связи тоже QRadioButton
inline QString radio()
{
    return "QRadioButton { border: none; background: transparent; color: rgb(45,55,75); spacing: 6px; }"
           "QRadioButton:disabled { color: rgb(165,165,165); }"
           "QRadioButton::indicator { width: 14px; height: 14px; border: 1px solid rgb(150,150,150); border-radius: 8px; background: white; }"
           "QRadioButton::indicator:checked { border: 5px solid rgb(60,120,230); width: 6px; height: 6px; }";
}

// палитра подсказок: белый фон и тёмный текст (стиль Qt/KDE берёт фон подсказки из палитры, а не из QSS)
inline void applyToolTipPalette()
{
    QPalette p = QToolTip::palette();
    p.setColor(QPalette::All, QPalette::ToolTipBase, Qt::white);
    p.setColor(QPalette::All, QPalette::ToolTipText, QColor(45, 55, 75));
    p.setColor(QPalette::All, QPalette::Window, Qt::white);
    p.setColor(QPalette::All, QPalette::WindowText, QColor(45, 55, 75));
    QToolTip::setPalette(p);
}

// общий стиль приложения: поля, списки, галочки, счётчики, вкладки, полосы хода
inline QString application()
{
    return
        "QMainWindow, QDialog { background-color: rgb(240,240,240); }"
        "QLineEdit, QSpinBox, QDoubleSpinBox { border: 1px solid rgb(190,190,190); border-radius: 5px; background: white;"
        " color: rgb(45,55,75); padding: 0px 5px; min-height: 26px; selection-background-color: rgb(60,120,230); }"
        "QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled { background: rgb(245,245,245); color: rgb(165,165,165);"
        " border-color: rgb(215,215,215); }"
        "QSpinBox::up-button, QSpinBox::down-button, QDoubleSpinBox::up-button, QDoubleSpinBox::down-button"
        " { width: 18px; border: none; background: transparent; }"
        "QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image: url(:/img/arrow_up.png); width: 10px; height: 6px; }"
        "QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image: url(:/img/arrow_down.png); width: 10px; height: 6px; }"
        "QSpinBox::up-arrow:disabled, QSpinBox::down-arrow:disabled,"
        " QDoubleSpinBox::up-arrow:disabled, QDoubleSpinBox::down-arrow:disabled { image: none; }"
        "QComboBox { border: 1px solid rgb(190,190,190); border-radius: 5px; background: white; color: rgb(45,55,75);"
        " padding: 0px 6px; min-height: 26px; }"
        "QComboBox:disabled { background: rgb(245,245,245); color: rgb(165,165,165); border-color: rgb(215,215,215); }"
        "QComboBox::drop-down { border: none; width: 22px; }"
        "QComboBox::down-arrow { image: url(:/img/arrow_down.png); width: 10px; height: 6px; }"
        "QComboBox QAbstractItemView { border: 1px solid rgb(190,190,190); background: white; selection-background-color: rgb(60,120,230); }"
        "QCheckBox { color: rgb(45,55,75); spacing: 6px; background: transparent; }"
        "QCheckBox:disabled { color: rgb(165,165,165); }"
        "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid rgb(150,150,150); border-radius: 3px; background: white; }"
        "QCheckBox::indicator:checked { border-color: rgb(50,100,210); background: rgb(60,120,230); image: url(:/img/check_white.png); }"
        "QCheckBox::indicator:disabled { border-color: rgb(205,205,205); background: rgb(245,245,245); }"
        "QCheckBox::indicator:checked:disabled { background: rgb(200,200,200); }"
        "QProgressBar { border: 1px solid rgb(190,190,190); border-radius: 5px; background: white; min-height: 18px; max-height: 18px;"
        " text-align: center; color: rgb(45,55,75); }"
        "QProgressBar::chunk { background: rgb(60,120,230); border-radius: 4px; }"
        "QTabWidget::pane { border: 1px solid rgb(205,205,205); border-radius: 10px; background: rgb(250,250,250); top: -1px; }"
        "QTabBar::tab { background: rgb(232,232,232); border: 1px solid rgb(205,205,205); border-bottom: none;"
        " border-top-left-radius: 8px; border-top-right-radius: 8px; padding: 5px 14px; margin-right: 2px; color: rgb(45,55,75); }"
        "QTabBar::tab:selected { background: rgb(250,250,250); }"
        "QPushButton { border: 1px solid rgb(190,190,190); border-radius: 6px; background-color: rgb(238,238,238);"
        " color: rgb(45,55,75); padding: 0px 12px; min-height: 26px; }"
        "QPushButton:hover { background-color: rgb(226,230,238); }"
        "QPushButton:pressed { background-color: rgb(210,214,222); }"
        "QPushButton:disabled { border-color: rgb(215,215,215); background-color: rgb(245,245,245); color: rgb(175,175,175); }"
        // подсказки - чёрный текст на белом, непрозрачные (в KDE по умолчанию полупрозрачные серые)
        "QToolTip { color: rgb(45,55,75); background-color: white; border: 1px solid rgb(190,190,190); padding: 3px; opacity: 255; }";
}
}

#endif // UISTYLE_H
