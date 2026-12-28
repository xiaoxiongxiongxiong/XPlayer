#include "MenuWidget.h"
#include <QMenuBar>
#include <QMenu>

CMenuWidget::CMenuWidget(QWidget *parent)
    : QWidget(parent)
{
    ui.setupUi(this);

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(30); // 与原生菜单栏高度一致
    // 创建菜单栏
    m_pMenuBar = new QMenuBar(this);
    m_pMenuBar->setObjectName("m_pMenuBar");
    m_pMenuBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_pMenuBar->setStyleSheet(
        "#m_pMenuBar {"
        "   background-color: #333333;"
        "   border: none;"
        "   border-bottom: none;"
        "}"
        "#m_pMenuBar::item {"
        "   padding: 7px 7px;"
        "   background: transparent;"
        "}"
        "#m_pMenuBar::item:selected {"
        "   background: #555555;"
        "}");
    ui.horizontalLayout->insertWidget(0, m_pMenuBar);

    connect(ui.m_btnMin, &QPushButton::clicked, this, &CMenuWidget::onBtnClickedMinimize);
    connect(ui.m_btnMax, &QPushButton::clicked, this, &CMenuWidget::onBtnClickedMaximize);
    connect(ui.m_btnClose, &QPushButton::clicked, this, &CMenuWidget::onBtnClickedClose);
}

CMenuWidget::~CMenuWidget()
{
    if (nullptr != m_pMenuBar)
    {
        delete m_pMenuBar;
        m_pMenuBar = nullptr;
    }
}

QMenu * CMenuWidget::addMenu(const QString & title)
{
    return m_pMenuBar->addMenu(title);
}

void CMenuWidget::onBtnClickedMinimize()
{
    emit minimizeClicked();
}

void CMenuWidget::onBtnClickedMaximize()
{
    emit maximizeClicked();
}

void CMenuWidget::onBtnClickedClose()
{
    emit closeClicked();
}
