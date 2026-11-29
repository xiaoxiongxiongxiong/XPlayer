#ifndef SPEEDWIDGET_H
#define SPEEDWIDGET_H

#include <QWidget>
#include "ui_SpeedWidget.h"

class CXPlayerSource;

class CSpeedWidget : public QWidget
{
    Q_OBJECT

public:
    explicit CSpeedWidget(const std::shared_ptr<CXPlayerSource> & ctx, QWidget * parent = nullptr);
    ~CSpeedWidget();

public slots:
    void onRadioButtonToggled(int id, bool checked);
    void onSliderValueChanged(int value);

protected:
    void paintEvent(QPaintEvent * event) override;
    bool eventFilter(QObject * obj, QEvent * event) override;

private:
    Ui::CSpeedWidget ui;

    QButtonGroup * m_grpSpeed = nullptr;
    std::shared_ptr<CXPlayerSource> m_ptrContext = nullptr;
};

#endif // SPEEDWIDGET_H
