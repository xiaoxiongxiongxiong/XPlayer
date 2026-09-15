#include "XPlayer.h"

#include <QScreen>
#include <QFileDialog>
#include <QMessageBox>
#include <QResizeEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QMenuBar>
#include <QPainter>
#include <QFileInfo>
#include <windows.h>

#include "MenuWidget.h"
#include "RecordWidget.h"
#include "SliderWidget.h"
#include "LinkWidget.h"
#include "SpeedWidget.h"
#include "FontWidget.h"
#include "CacheWidget.h"

#include "utils/xplayer_log.h"
#include "utils/xplayer_utils.h"
#include "config/xplayer_config.h"
#include "renderer/xplayer_audio_render_sdl.h"
#include "xplayer_source.h"

XPlayer::XPlayer(QWidget * parent)
    : QMainWindow(parent)
{
    ui.setupUi(this);

    setWindowFlags(Qt::FramelessWindowHint);
    setAcceptDrops(true);
    setMouseTracking(true);
    centralWidget()->setMouseTracking(true);
    QCoreApplication::instance()->installEventFilter(this);

    moveCenter();

    initMenuBar();

    connect(ui.m_btnVolume, SIGNAL(clicked()), this, SLOT(onBtnClickedVolume()));
    connect(ui.m_btnMode, SIGNAL(clicked()), this, SLOT(onBtnClickedMode()));
    connect(ui.m_btnCtrl, SIGNAL(clicked()), this, SLOT(onBtnClickedCtrl()));
    connect(ui.m_btnNext, SIGNAL(clicked()), this, SLOT(onBtnClickedNext()));
    connect(ui.m_btnLast, SIGNAL(clicked()), this, SLOT(onBtnClickedLast()));
    connect(ui.m_btnStop, SIGNAL(clicked()), this, SLOT(onBtnClickedStop()));
    connect(ui.m_btnMore, SIGNAL(clicked()), this, SLOT(onBtnClickedMore()));

    m_pVodWidget = new CRecordWidget(this);
    connect(m_pVodWidget, &CRecordWidget::itemDbclicked, this, &XPlayer::onLstDbclickedRecord);

    m_pLiveWidget = new CRecordWidget(this);
    connect(m_pLiveWidget, &CRecordWidget::itemDbclicked, this, &XPlayer::onLstDbclickedRecord);

    ui.m_sldProgress->installEventFilter(this);
    ui.m_wndScreen->installEventFilter(this);
    ui.m_wndScreen->setMouseTracking(true);

    // 创建音量滑块（初始隐藏）
    m_pVolumeWidget = new CSliderWidget(this);
    m_pVolumeWidget->hide();

    ui.m_btnVolume->installEventFilter(this);

    // 悬停显示逻辑：加一点延迟防止误触
    m_tmVolume = new QTimer(this);
    m_tmVolume->setSingleShot(true);
    m_tmVolume->setInterval(200);
    connect(m_tmVolume, &QTimer::timeout, this, &XPlayer::onVolumeButtonEnter);
    connect(m_pVolumeWidget, &CSliderWidget::valueChanged, this, &XPlayer::onVolumeChanged);

    loadConfig();
}

XPlayer::~XPlayer()
{
    if (nullptr != m_grpVideoRenderers)
    {
        delete m_grpVideoRenderers;
        m_grpVideoRenderers = nullptr;
    }

    if (nullptr != m_grpVideoTracks)
    {
        delete m_grpVideoTracks;
        m_grpVideoTracks = nullptr;
    }

    if (nullptr != m_grpAudioTracks)
    {
        delete m_grpAudioTracks;
        m_grpAudioTracks = nullptr;
    }

    if (nullptr != m_grpAudioDevices)
    {
        delete m_grpAudioDevices;
        m_grpAudioDevices = nullptr;
    }

    if (nullptr != m_pVolumeWidget)
    {
        delete m_pVolumeWidget;
        m_pVolumeWidget = nullptr;
    }

    if (nullptr != m_pSpeedWidget)
    {
        delete m_pSpeedWidget;
        m_pSpeedWidget = nullptr;
    }

    unloadConfig();
}

void XPlayer::keyPressEvent(QKeyEvent * event)
{
    QWidget::keyPressEvent(event);
}

void XPlayer::keyReleaseEvent(QKeyEvent * event)
{
    if (Qt::Key_Tab == event->key())
    {
        static bool flag = true;
        CXPlayerSource::uniqueInstance().showDetail(flag);
        flag = !flag;
    }

    QWidget::keyReleaseEvent(event);
}

void XPlayer::mousePressEvent(QMouseEvent * event)
{
    if (event->button() != Qt::LeftButton)
    {
        QMainWindow::mousePressEvent(event);
        return;
    }

    m_blPressed = true;
    m_ptStart = event->globalPos();
    m_recStart = geometry();
}

void XPlayer::mouseMoveEvent(QMouseEvent * event)
{
    if (m_blPressed)
    {
        const auto delta = event->globalPos() - m_ptStart;
        if (0 == m_uiEdge)
        {
            move(m_recStart.x() + delta.x(), m_recStart.y() + delta.y());
        }
        else
        {
            int x = m_recStart.x();
            int y = m_recStart.y();
            int w = m_recStart.width();
            int h = m_recStart.height();

            if (Qt::Edge::LeftEdge & m_uiEdge)
            {
                x += delta.x();
                w -= delta.x();
            }
            else if (Qt::Edge::RightEdge & m_uiEdge)
            {
                w += delta.x();
            }

            if (Qt::Edge::TopEdge & m_uiEdge)
            {
                y += delta.y();
                h -= delta.y();
            }
            else if (Qt::Edge::BottomEdge & m_uiEdge)
            {
                h += delta.y();
            }

            setGeometry(x, y, qMax(w, minimumWidth()), qMax(h, minimumHeight()));
        }
        return;
    }

    updateCursorShape(event->pos());

    QMainWindow::mouseMoveEvent(event);
}

void XPlayer::mouseReleaseEvent(QMouseEvent * event)
{
    if (event->button() == Qt::LeftButton)
    {
        m_blPressed = false;
    }
    QMainWindow::mouseReleaseEvent(event);
}

void XPlayer::resizeEvent(QResizeEvent * event)
{
    if (XPLAYER_STATE_NONE != CXPlayerSource::uniqueInstance().state())
    {
        int width = 0, height = 0;
        getDisplaySize(width, height);
        CXPlayerSource::uniqueInstance().resize(width, height);
    }
}

void XPlayer::timerEvent(QTimerEvent * event)
{
    if (m_iTid == event->timerId() && XPLAYER_STATE_NONE != CXPlayerSource::uniqueInstance().state())
    {
        if (XPLAYER_STATE_OVER == CXPlayerSource::uniqueInstance().state())
        {
            cleanup();
            return;
        }

        auto pos = static_cast<int>(CXPlayerSource::uniqueInstance().progress());
        if (pos > 0)
            ui.m_sldProgress->setValue(pos);
    }
}

bool XPlayer::eventFilter(QObject * obj, QEvent * event)
{
    if (obj == ui.m_sldProgress && (QEvent::MouseButtonPress == event->type() || QEvent::MouseButtonRelease == event->type()))
    {
        auto * ev = static_cast<QMouseEvent *>(event);
        if (Qt::LeftButton == ev->button())
        {
            // 获取点击位置
            QPoint pos = ev->pos();

            // 水平滑块（备用）
            int width = ui.m_sldProgress->width();
            double ratio = static_cast<double>(pos.x()) / width;
            ratio = qBound(0.0, ratio, 1.0);

            int range = ui.m_sldProgress->maximum() - ui.m_sldProgress->minimum();
            int value = ui.m_sldProgress->minimum() + qRound(ratio * range);
            ui.m_sldProgress->setValue(value);
            CXPlayerSource::uniqueInstance().seek(value);
            return true;
        }
    }

    if (QEvent::MouseMove == event->type() && !m_blPressed)
    {
        QWidget * widget = qobject_cast<QWidget *>(obj);
        // 确保事件发生在本窗口及其子控件上
        if (nullptr != widget && this == widget->window())
        {
            QMouseEvent * ev = static_cast<QMouseEvent *>(event);
            QPoint pos = this->mapFromGlobal(ev->globalPos());
            updateCursorShape(pos);
        }
    }

    if (obj == ui.m_btnVolume)
    {
        if (QEvent::Enter == event->type())
        {
            m_tmVolume->start();
            return true;
        }
        else if (QEvent::Leave == event->type())
        {
            m_tmVolume->stop();
            m_pVolumeWidget->hideSlider();
            return true;
        }
        else if (QEvent::Wheel == event->type())
        {
            QWheelEvent * wheel = static_cast<QWheelEvent *>(event);
            //if (!m_isMuted) {
            int delta = wheel->angleDelta().y();
            int step = (delta > 0) ? 1 : -1;
            int current = m_pVolumeWidget->getValue();
            int vol = qBound(0, current + step, 128);

            m_pVolumeWidget->setValue(vol);
            onVolumeChanged(vol);
            //}
            return true;
        }
    }
    
    if (obj == ui.m_wndScreen && QEvent::MouseButtonDblClick == event->type())
    {
        toggleFullScreen();

        return true;
    }

    return QMainWindow::eventFilter(obj, event);
}

void XPlayer::dragEnterEvent(QDragEnterEvent * event)
{
    if (!event->mimeData()->hasUrls())
    {
        event->ignore();
        return;
    }

    event->acceptProposedAction();
}

void XPlayer::dropEvent(QDropEvent * event)
{
    const QMimeData * mime_data = event->mimeData();
    if (!mime_data->hasUrls())
        return;

    QList<QUrl> urls = mime_data->urls();
    if (1 != urls.size())
        return;

    cleanup();

    QString strFileName = urls[0].toLocalFile();
    QFileInfo fileInfo(strFileName);

    m_pVodWidget->addRecord(fileInfo.fileName(), strFileName);

    play(strFileName.toStdString());
}

void XPlayer::onBtnClickedMinimize()
{
    if (Qt::WindowMinimized == this->windowState())
        this->showNormal();
    else
        this->showMinimized();
}

void XPlayer::onBtnClickedMaximize()
{
    if (Qt::WindowMaximized == this->windowState())
        this->showNormal();
    else
        this->showMaximized();
}

void XPlayer::onBtnClickedClose()
{
    cleanup();
    QApplication * app;
    app->quit();
}

void XPlayer::onBtnClickedVolume()
{
    auto val = m_pVolumeWidget->getValue();
    if (val > 0)
    {
        m_pVolumeWidget->setValue(0);
        CXPlayerSource::uniqueInstance().setVolume(0);
        ui.m_btnVolume->setIcon(QIcon(":/XPlayer/res/silence.ico"));
    }
    else
    {
        m_pVolumeWidget->setValue(50);
        CXPlayerSource::uniqueInstance().setVolume(64);
        ui.m_btnVolume->setIcon(QIcon(":/XPlayer/res/voice.ico"));
    }
}

void XPlayer::onBtnClickedVod()
{
    const QString strFilter = tr("mp4(*.mp4);;mpegts(*.ts);;All Files(*.*)");
    QString strFileName = QFileDialog::getOpenFileName(this, QStringLiteral("文件对话框"), "F:\\media", strFilter);
    if (strFileName.isEmpty())
        return;

    cleanup();

    QFileInfo fileInfo(strFileName);
    m_pVodWidget->addRecord(fileInfo.fileName(), strFileName);

    play(strFileName.toStdString());
}

void XPlayer::onBtnClickedLive()
{
    std::vector<QString> urls;
    m_pLiveWidget->getRecord(urls);

    CLinkWidget lw(this);
    lw.setRecord(urls);
    auto ret = lw.exec();
    if (QDialog::Accepted != ret)
        return;

    cleanup();

    auto url = lw.getUrl();
    m_pLiveWidget->addRecord(url, url);

    play(url.toStdString());
}

void XPlayer::onBtnClickedFont()
{
    FontWidget fw;
    fw.exec();
}

void XPlayer::onBtnClickedCache()
{
    CacheWidget cw;
    cw.exec();
}

void XPlayer::onBtnClickedMode()
{
    auto mode = ui.m_btnMode->property("mode").toInt();
    mode = (mode + 1) % 4;

    showPlayModeIcon(mode);

    ui.m_btnMode->setProperty("mode", mode);
}

void XPlayer::onBtnClickedCtrl()
{
    const auto & state = CXPlayerSource::uniqueInstance().state();
    if (XPLAYER_STATE_NONE == state)
        return;

    if (XPLAYER_STATE_PLAYING == state)
    {
        ui.m_btnCtrl->setIcon(QIcon(":/XPlayer/res/pause.ico"));
        ui.m_btnCtrl->setToolTip(QStringLiteral("播放"));
        CXPlayerSource::uniqueInstance().pause(true);
    }
    else if (XPLAYER_STATE_PAUSE == state)
    {
        ui.m_btnCtrl->setIcon(QIcon(":/XPlayer/res/play.ico"));
        ui.m_btnCtrl->setToolTip(QStringLiteral("暂停"));
        CXPlayerSource::uniqueInstance().pause(false);
    }
}

void XPlayer::onBtnClickedCamera()
{
    QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("暂未实现！"));
}

void XPlayer::onBtnClickedStop()
{
    cleanup();
}

void XPlayer::onBtnClickedLast()
{
    if (nullptr != m_pVodWidget)
    {
        m_pVodWidget->lastRecord();
    }
}

void XPlayer::onBtnClickedNext()
{
    if (nullptr != m_pVodWidget)
    {
        m_pVodWidget->nextRecord();
    }
}

void XPlayer::onBtnClickedMore()
{
    auto rect = ui.m_btnMore->geometry();
    QPoint pos(rect.left(), rect.top() - m_pmnuMore->sizeHint().height());
    m_pmnuMore->exec(ui.m_btnMore->parentWidget()->mapToGlobal(pos));
}

void XPlayer::onBtnClickedSpeed()
{
    if (nullptr == m_pSpeedWidget)
        m_pSpeedWidget = new CSpeedWidget(this);

    if (nullptr == m_pSpeedWidget)
    {
        QMessageBox::critical(this, QStringLiteral("错误"), QStringLiteral("倍速控制界面实例化失败！"));
        return;
    }

    auto tmp = m_pSpeedWidget->geometry();
    auto rect = ui.m_btnMore->geometry();
    const auto x = rect.left() - tmp.width() + rect.width();
    const auto y = rect.top() - tmp.height();
    QPoint pos(x, y);
    m_pSpeedWidget->move(ui.m_btnMore->parentWidget()->mapToGlobal(pos));
    m_pSpeedWidget->show();
}

void XPlayer::onBtnClickedVodRecord()
{
    showPlayRecord(m_pVodWidget);
}

void XPlayer::onBtnClickedLiveRecord()
{
    showPlayRecord(m_pLiveWidget);
}

void XPlayer::onVolumeButtonEnter()
{
    if (!m_pVolumeWidget->isVisible())
    {
        QRect rect = ui.m_btnVolume->rect();
        QPoint tlr = ui.m_btnVolume->mapToGlobal(rect.topLeft());
        int height = m_pVolumeWidget->height();
        QPoint pos(tlr.x(), tlr.y() - height);
        m_pVolumeWidget->showSlider(pos);
    }
}

void XPlayer::onVolumeChanged(int vol)
{
    if (0 == vol)
        ui.m_btnVolume->setIcon(QIcon(":/XPlayer/res/silence.ico"));
    else
        ui.m_btnVolume->setIcon(QIcon(":/XPlayer/res/voice.ico"));
    CXPlayerSource::uniqueInstance().setVolume(vol);
    CXPlayerConfig::uniqueInstance().set<xplayer_audio_volume_t>(vol);
}

void XPlayer::onLstDbclickedRecord(QListWidgetItem * item)
{
    if (nullptr == item)
        return;

    cleanup();

    auto path = item->data(Qt::UserRole + 1).toString();
    play(path.toStdString());
}

void XPlayer::onVideoRendererTriggered(QAction * action)
{
    if (nullptr == action)
        return;

    auto mode = static_cast<XPLAYER_VIDEO_RENDERER_TYPE>(action->data().toInt());
    CXPlayerSource::uniqueInstance().selectVideoRenderer(mode);
}

void XPlayer::onVideoTracksTriggered(QAction * action)
{
    if (nullptr == action)
        return;

    auto index = action->data().toInt();
    CXPlayerSource::uniqueInstance().selectStream(index, true);
}

void XPlayer::onAudioTracksTriggered(QAction * action)
{
    if (nullptr == action)
        return;

    auto index = action->data().toInt();
    CXPlayerSource::uniqueInstance().selectStream(index, false);
}

void XPlayer::moveCenter()
{
    QScreen * screen = QGuiApplication::primaryScreen();
    auto screen_rect = screen->geometry();
    auto cx = screen_rect.width() / 2;
    auto cy = screen_rect.height() / 2;
    auto rect = this->frameGeometry();
    auto dx = cx - rect.width() / 2;
    auto dy = cy - rect.height() / 2;
    move(dx, dy);
}

void XPlayer::initMenuBar()
{
    initMediaMenuBar();
    initVideoMenuBar();
    initAudioMenuBar();
    initSettingMenuBar();
    initMoreMenuBar();
    initHelpMenuBar();

    connect(ui.m_widgetMenu, &CMenuWidget::minimizeClicked, this, &XPlayer::onBtnClickedMinimize);
    connect(ui.m_widgetMenu, &CMenuWidget::maximizeClicked, this, &XPlayer::onBtnClickedMaximize);
    connect(ui.m_widgetMenu, &CMenuWidget::closeClicked, this, &XPlayer::onBtnClickedClose);
}

void XPlayer::initMediaMenuBar()
{
    auto * mnu = ui.m_widgetMenu->addMenu(QStringLiteral("媒体"));
    auto * act = mnu->addAction(QStringLiteral("文件"));
    act->setIcon(QIcon(":/XPlayer/res/vod.ico"));
    act->setShortcut(QKeySequence::Open);
    connect(act, &QAction::triggered, this, &XPlayer::onBtnClickedVod);

    act = mnu->addAction(QStringLiteral("链接"));
    act->setIcon(QIcon(":/XPlayer/res/live.ico"));
    act->setShortcut(QKeySequence::Underline);
    connect(act, &QAction::triggered, this, &XPlayer::onBtnClickedLive);

    act = mnu->addAction(QStringLiteral("摄像头"));
    connect(act, &QAction::triggered, this, &XPlayer::onBtnClickedCamera);
}

void XPlayer::initVideoMenuBar()
{
    auto * mnu = ui.m_widgetMenu->addMenu(QStringLiteral("视频"));

    // 视频解码器
    m_grpVideoDecoders = new QActionGroup(this);
    m_grpVideoDecoders->setExclusive(true);

    auto * decoders = mnu->addMenu(QStringLiteral("解码器"));
    auto * decoder = decoders->addAction(QStringLiteral("Hardware"));
    decoder->setCheckable(true);
    decoder->setChecked(true);
    m_grpVideoDecoders->addAction(decoder);

    decoder = decoders->addAction(QStringLiteral("Software"));
    decoder->setCheckable(true);
    m_grpVideoDecoders->addAction(decoder);

    // 视频渲染器
    m_grpVideoRenderers = new QActionGroup(this);
    m_grpVideoRenderers->setExclusive(true);
    connect(m_grpVideoRenderers, &QActionGroup::triggered, this, &XPlayer::onVideoRendererTriggered);

    auto * renderers = mnu->addMenu(QStringLiteral("渲染器"));
    auto * renderer = renderers->addAction(QStringLiteral("SDL2"));
    renderer->setCheckable(true);
    renderer->setChecked(true);
    renderer->setData(QVariant::fromValue((int)XPLAYER_VIDEO_RENDERER_SDL2));
    m_grpVideoRenderers->addAction(renderer);

    renderer = renderers->addAction(QStringLiteral("OpenGL"));
    renderer->setCheckable(true);
    renderer->setChecked(false);
    renderer->setData(QVariant::fromValue((int)XPLAYER_VIDEO_RENDERER_OPENGL));
    m_grpVideoRenderers->addAction(renderer);

    // 视频轨道
    m_grpVideoTracks = new QActionGroup(this);
    m_grpVideoTracks->setExclusive(true);
    connect(m_grpVideoTracks, &QActionGroup::triggered, this, &XPlayer::onVideoTracksTriggered);

    m_pmnuVideoTracks = mnu->addMenu(QStringLiteral("轨道"));
    auto * track = m_pmnuVideoTracks->addAction(QStringLiteral("禁用"));
    track->setCheckable(true);
    track->setChecked(true);
    track->setData(QVariant::fromValue(-1));
    m_grpVideoTracks->addAction(track);
}

void XPlayer::initAudioMenuBar()
{
    auto * mnu = ui.m_widgetMenu->addMenu(QStringLiteral("音频"));

    // 音频设备
    m_grpAudioDevices = new QActionGroup(this);
    m_grpAudioDevices->setExclusive(true);

    auto * devices = mnu->addMenu(QStringLiteral("设备"));
    auto * device = devices->addAction(QStringLiteral("默认"));
    device->setCheckable(true);
    device->setChecked(true);
    m_grpAudioDevices->addAction(device);

    std::vector<std::string> lst;
    CXPlayerAudioRender::devicesList(lst);
    for (const auto & tmp : lst)
    {
        device = devices->addAction(QString::fromStdString(tmp));
        device->setCheckable(true);
        device->setChecked(false);
        m_grpAudioDevices->addAction(device);
    }

    // 音频轨道
    m_grpAudioTracks = new QActionGroup(this);
    m_grpAudioTracks->setExclusive(true);
    connect(m_grpAudioTracks, &QActionGroup::triggered, this, &XPlayer::onAudioTracksTriggered);

    m_pmnuAudioTracks = mnu->addMenu(QStringLiteral("轨道"));
    auto * track = m_pmnuAudioTracks->addAction(QStringLiteral("禁用"));
    track->setCheckable(true);
    track->setChecked(true);
    track->setData(QVariant::fromValue(-1));
    m_grpAudioTracks->addAction(track);
}

void XPlayer::initSettingMenuBar()
{
    auto * mnu = ui.m_widgetMenu->addMenu(QStringLiteral("设置"));

    auto * font = mnu->addAction(QStringLiteral("字体"));
    connect(font, &QAction::triggered, this, &XPlayer::onBtnClickedFont);

    auto * cache = mnu->addAction(QStringLiteral("缓冲"));
    connect(cache, &QAction::triggered, this, &XPlayer::onBtnClickedCache);
}

void XPlayer::initMoreMenuBar()
{
    m_pmnuMore = new QMenu(this);
    m_pmnuMore->setStyleSheet(
        "QMenu {"
        "   background-color: black;"
        "   color: white;"
        "   border: none;"            // 去掉默认边框
        "   padding: 8px 8px;"        // 上下留出一点内边距
        "}"
        "QMenu::item {"
        "   padding: 2px 5px;"       // 菜单项的左右内边距
        "}"
        "QMenu::item:selected {"
        "   background-color: #333333;" // 鼠标悬停时背景变为深灰色
        "}"
        "QMenu::separator {"
        "   height: 1px;"
        "   background-color: white;"
        "   margin: 4px 5px;"
        "}"
    );

    auto * act = m_pmnuMore->addAction(QStringLiteral("播放倍速"));
    act->setIcon(QIcon(":/XPlayer/res/forward.ico"));
    connect(act, &QAction::triggered, this, &XPlayer::onBtnClickedSpeed);

    m_pmnuMore->addSeparator();

    act = m_pmnuMore->addAction(QStringLiteral("点播记录"));
    act->setIcon(QIcon(":/XPlayer/res/RecordList.ico"));
    connect(act, &QAction::triggered, this, &XPlayer::onBtnClickedVodRecord);

    act = m_pmnuMore->addAction(QStringLiteral("直播记录"));
    act->setIcon(QIcon(":/XPlayer/res/PlayList.ico"));
    connect(act, &QAction::triggered, this, &XPlayer::onBtnClickedLiveRecord);
}

void XPlayer::initHelpMenuBar()
{
    auto * mnu = ui.m_widgetMenu->addMenu(QStringLiteral("帮助(H)"));
    mnu->addAction(QStringLiteral("关于(A)"));
}

void XPlayer::showPlayModeIcon(int mode)
{
    switch (mode)
    {
    case 0:
        ui.m_btnMode->setIcon(QIcon(":/XPlayer/res/cycle.ico"));
        ui.m_btnMode->setToolTip(QStringLiteral("循环播放"));
        break;
    case 1:
        ui.m_btnMode->setIcon(QIcon(":/XPlayer/res/single.ico"));
        ui.m_btnMode->setToolTip(QStringLiteral("单曲循环"));
        break;
    case 2:
        ui.m_btnMode->setIcon(QIcon(":/XPlayer/res/sequence.ico"));
        ui.m_btnMode->setToolTip(QStringLiteral("顺序播放"));
        break;
    case 3:
        ui.m_btnMode->setIcon(QIcon(":/XPlayer/res/random.ico"));
        ui.m_btnMode->setToolTip(QStringLiteral("随机播放"));
        break;
    default:
        break;
    }

    CXPlayerConfig::uniqueInstance().set<xplayer_common_mode_t>(mode);
}

void XPlayer::showPlayRecord(CRecordWidget * widget)
{
    if (nullptr == widget)
        return;

    auto tmp = widget->geometry();
    auto rect = ui.m_btnMore->geometry();
    const auto x = rect.left() - tmp.width() + rect.width();
    const auto y = rect.top() - tmp.height();
    QPoint pos(x, y);
    widget->move(ui.m_btnMore->parentWidget()->mapToGlobal(pos));
    widget->show();
}

void XPlayer::updateCursorShape(const QPoint & pt)
{
    // 定义一个“忽略列表”, QPushButton加进去
    QWidget * target_widget = QApplication::widgetAt(QCursor::pos());
    if (nullptr != target_widget)
    {
        QString strClassName = QString::fromLatin1(target_widget->metaObject()->className());
        QStringList ignoreList = {
            "QMenuBar",
            "QMenu",
            "QComboBox",
            "QListWidget",
            "QTableWidget",
            "QPushButton"
        };
        if (ignoreList.contains(strClassName))
        {
            setCursor(Qt::ArrowCursor);
            return;
        }
    }

    const int edge_width = 10;

    int x = pt.x();
    int y = pt.y();
    int w = width();
    int h = height();

    m_uiEdge = 0u;
    // 左侧
    if (x < edge_width)
        m_uiEdge |= Qt::Edge::LeftEdge;
    // 上侧
    if (y < edge_width)
        m_uiEdge |= Qt::Edge::TopEdge;
    // 右侧
    if (w - edge_width < x)
        m_uiEdge |= Qt::Edge::RightEdge;
    // 下侧
    if (h - edge_width < y)
        m_uiEdge |= Qt::Edge::BottomEdge;

    // 变换形状
    switch (m_uiEdge)
    {
    case Qt::Edge::LeftEdge:
    case Qt::Edge::RightEdge:
        setCursor(Qt::SizeHorCursor);
        break;
    case Qt::Edge::TopEdge:
    case Qt::Edge::BottomEdge:
        setCursor(Qt::SizeVerCursor);
        break;
    case (Qt::Edge::LeftEdge | Qt::Edge::TopEdge):
    case (Qt::Edge::RightEdge | Qt::Edge::BottomEdge):
        setCursor(Qt::SizeFDiagCursor);
        break;
    case (Qt::Edge::LeftEdge | Qt::Edge::BottomEdge):
    case (Qt::Edge::RightEdge | Qt::Edge::TopEdge):
        setCursor(Qt::SizeBDiagCursor);
        break;
    default:
        setCursor(Qt::ArrowCursor);
        break;
    }
}

void XPlayer::play(const std::string & url)
{
    if (!CXPlayerSource::uniqueInstance().open(url))
    {
        auto * err = CXPlayerSource::uniqueInstance().err();
        QMessageBox::warning(this, QStringLiteral("警告"), QStringLiteral("%1！").arg(err));
        return;
    }

    int64_t duration_ms = CXPlayerSource::uniqueInstance().duration();
    if (duration_ms > 0)
    {
        ui.m_sldProgress->setEnabled(true);
        ui.m_sldProgress->setMaximum(static_cast<int>(duration_ms));
    }
    else
        ui.m_sldProgress->setEnabled(false);

    std::vector<int> ais;
    std::vector<int> vis;
    CXPlayerSource::uniqueInstance().getStreamsInfo(ais, vis);

    auto actions = m_grpAudioTracks->actions();
    if (1 == actions.size() && !ais.empty())
        actions.at(0)->setChecked(false);

    for (auto iter = ais.cbegin(); iter != ais.cend(); ++iter)
    {
        const auto index = static_cast<int>(std::distance(ais.cbegin(), iter));
        auto * act = new QAction(this);
        act->setCheckable(true);
        act->setChecked(0 == index);
        act->setText(QStringLiteral("音轨%1").arg(index));
        act->setData(QVariant::fromValue(*iter));
        act->setObjectName(QStringLiteral("m_actAudio%1").arg(index));
        m_pmnuAudioTracks->addAction(act);
        m_grpAudioTracks->addAction(act);
    }

    actions = m_grpVideoTracks->actions();
    if (1 == actions.size() && !vis.empty())
        actions.at(0)->setChecked(false);

    for (auto iter = vis.cbegin(); iter != vis.cend(); iter++)
    {
        const auto index = static_cast<int>(std::distance(vis.cbegin(), iter));
        auto * act = new QAction(this);
        act->setCheckable(true);
        act->setChecked(0 == index);
        act->setText(QStringLiteral("视轨%1").arg(index));
        act->setData(QVariant::fromValue(*iter));
        act->setObjectName(QStringLiteral("m_actVideo%1").arg(index));
        m_pmnuVideoTracks->addAction(act);
        m_grpVideoTracks->addAction(act);
    }

    // 为了解决SDL_DestroyWindow后画面显示问题
    ui.m_wndScreen->hide();
    ui.m_wndScreen->show();
    int width = 0, height = 0;
    getDisplaySize(width, height);

    QString device;
    auto * act = m_grpAudioDevices->checkedAction();
    if (nullptr != act)
    {
        device = act->text();
        if (QStringLiteral("默认") == device)
            device.clear();
    }

    auto speed = CXPlayerConfig::uniqueInstance().get<xplayer_speed_realtime_t>();
    CXPlayerSource::uniqueInstance().setSpeed(speed);
    if (!CXPlayerSource::uniqueInstance().play(ui.m_wndScreen, width, height, device.toStdString()))
    {
        auto * err = CXPlayerSource::uniqueInstance().err();
        QMessageBox::warning(this, QStringLiteral("警告"), QStringLiteral("%1！").arg(err));
        return;
    }
    ui.m_btnCtrl->setIcon(QIcon(":/XPlayer/res/play.ico"));
    ui.m_btnCtrl->setToolTip(QStringLiteral("暂停"));
    m_iTid = startTimer(std::chrono::milliseconds(10));
}

void XPlayer::cleanup()
{
    if (XPLAYER_STATE_NONE != CXPlayerSource::uniqueInstance().state())
    {
        CXPlayerSource::uniqueInstance().close();
    }

    if (m_iTid > -1)
    {
        killTimer(m_iTid);
        m_iTid = -1;
    }

    ui.m_btnCtrl->setIcon(QIcon(":/XPlayer/res/pause.ico"));
    ui.m_btnCtrl->setToolTip(QStringLiteral("播放"));
    ui.m_sldProgress->setValue(0);

    auto actions = m_grpVideoTracks->actions();
    for (auto & action : actions)
    {
        if (-1 == action->data().toInt())
        {
            action->setChecked(true);
            continue;
        }
        m_grpVideoTracks->removeAction(action);
    }

    actions = m_grpAudioTracks->actions();
    for (auto & action : actions)
    {
        if (-1 == action->data().toInt())
        {
            action->setChecked(true);
            continue;
        }
        m_grpAudioTracks->removeAction(action);
    }

    actions = m_pmnuAudioTracks->actions();
    for (auto & action : actions)
    {
        if (-1 == action->data().toInt())
            continue;

        m_pmnuAudioTracks->removeAction(action);
        if (nullptr == action->parent())
            delete action;
    }

    actions = m_pmnuVideoTracks->actions();
    for (auto & action : actions)
    {
        if (-1 == action->data().toInt())
            continue;

        m_pmnuVideoTracks->removeAction(action);
        if (nullptr == action->parent())
            delete action;
    }
}

bool XPlayer::loadConfig()
{
    const auto path = QCoreApplication::applicationDirPath();
    const auto strConfigPath = path + "/config/config.json";
    const auto strVodPath = path + "/config/vod.json";
    const auto strLivePath = path + "/config/live.json";

    auto strLogFile = QString::fromStdString(xpu_ms2str(xpu_time_ms()));
    strLogFile.remove(':').replace(' ', '_').replace('.', '_').append(".log");
    auto strLogPath = path.toLocal8Bit().toStdString().append("/logs/").append(strLogFile.toStdString());

    CXPlayerConfig::uniqueInstance().load(strConfigPath.toLocal8Bit().toStdString());
    auto strFontPath = QString::fromStdString(CXPlayerConfig::uniqueInstance().get<xplayer_font_path_t>());
    if (strFontPath.isEmpty())
    {
        strFontPath = path + QStringLiteral("/fonts/微软雅黑.ttc");
        CXPlayerConfig::uniqueInstance().set<xplayer_font_path_t>(strFontPath.toUtf8().toStdString());
    }

    m_pVodWidget->loadRecord(strVodPath);
    m_pLiveWidget->loadRecord(strLivePath);

    CXPlayerSource::uniqueInstance().setFontPath(strFontPath.toUtf8().toStdString());
    CXPlayerSource::uniqueInstance().setFontSize(CXPlayerConfig::uniqueInstance().get<xplayer_font_size_t>());
    CXPlayerSource::uniqueInstance().setFontColor(CXPlayerConfig::uniqueInstance().get<xplayer_font_color_t>());

    const auto vol = CXPlayerConfig::uniqueInstance().get<xplayer_audio_volume_t>();
    m_pVolumeWidget->setValue(vol);
    CXPlayerSource::uniqueInstance().setVolume(vol);

    showPlayModeIcon(CXPlayerConfig::uniqueInstance().get<xplayer_common_mode_t>());

    CXPlayerLog::uniqueInstance().open(strLogPath, XPLAYER_LOG_LEVEL::XPLAYER_LOG_INFO);

    return true;
}

void XPlayer::unloadConfig()
{
    CXPlayerConfig::uniqueInstance().unload();

    if (nullptr != m_pVodWidget)
    {
        m_pVodWidget->unloadRecord();
        delete m_pVodWidget;
        m_pVodWidget = nullptr;
    }

    if (nullptr != m_pLiveWidget)
    {
        m_pLiveWidget->unloadRecord();
        delete m_pLiveWidget;
        m_pLiveWidget = nullptr;
    }
}

void XPlayer::toggleFullScreen()
{
    if (!m_blFullScreen)
    {
        m_wndScreenParent = ui.m_wndScreen->parentWidget();
        ui.m_wndScreen->setParent(nullptr);
        this->hide();
        ui.m_wndScreen->showFullScreen();
        m_blFullScreen = true;
    }
    else
    {
        ui.m_wndScreen->showNormal();
        ui.m_wndScreen->setParent(m_wndScreenParent);
        ui.verticalLayout_2->insertWidget(0, ui.m_wndScreen);
        this->show();
        this->activateWindow();
        m_blFullScreen = false;
    }

    if (XPLAYER_STATE_NONE != CXPlayerSource::uniqueInstance().state())
    {
        int width = 0, height = 0;
        getDisplaySize(width, height);
        CXPlayerSource::uniqueInstance().resize(width, height);
    }
}

void XPlayer::getDisplaySize(int & width, int & height)
{
    auto * screen = QGuiApplication::primaryScreen();
    auto size = ui.m_wndScreen->size();
    auto ratio = screen->devicePixelRatio();
    width = size.width() * ratio;
    height = size.height() * ratio;
}
