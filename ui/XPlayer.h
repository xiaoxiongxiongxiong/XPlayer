#pragma once

#include <QtWidgets/QMainWindow>
#include <QtWidgets/QListWidget>
#include <QMenu>
#include <QActionGroup>
#include "ui_XPlayer.h"

class QMenuBar;
class CSliderWidget;
class CRecordWidget;
class CSpeedWidget;
class CXPlayerSource;
typedef struct _xplayer_specs_t xplayer_specs_t;

class XPlayer : public QMainWindow
{
    Q_OBJECT

public:
    XPlayer(QWidget * parent = nullptr);
    ~XPlayer();

protected:
    void keyPressEvent(QKeyEvent * event) override;
    void keyReleaseEvent(QKeyEvent * event) override;
    void mousePressEvent(QMouseEvent * event) override;   // 鼠标点击
    void mouseMoveEvent(QMouseEvent * event) override;    // 鼠标移动
    void mouseReleaseEvent(QMouseEvent * event) override; // 鼠标释放
    void timerEvent(QTimerEvent * event) override;
    bool eventFilter(QObject * obj, QEvent * event) override;
    void dragEnterEvent(QDragEnterEvent * event) override;
    void dropEvent(QDropEvent * event) override;
    void resizeEvent(QResizeEvent * event) override;

private slots:
    void onBtnClickedMinimize();
    void onBtnClickedMaximize();
    void onBtnClickedClose();

    void onBtnClickedVolume();
    void onBtnClickedVod();
    void onBtnClickedLive();
    void onBtnClickedCamera();
    void onBtnClickedFont();
    void onBtnClickedCache();
    void onBtnClickedMode();
    void onBtnClickedCtrl();
    void onBtnClickedStop();
    void onBtnClickedLast();
    void onBtnClickedNext();
    void onBtnClickedMore();

    // 播放倍速
    void onBtnClickedSpeed();
    // 播放记录
    void onBtnClickedVodRecord();
    void onBtnClickedLiveRecord();

    void onVolumeButtonEnter();
    void onVolumeChanged(int vol);
    void onLstDbclickedRecord(QListWidgetItem * item);
    void onVideoTracksTriggered(QAction * action);
    void onAudioTracksTriggered(QAction * action);

private:
    // 居中
    void moveCenter();

    // 初始化菜单栏
    void initMenuBar();

    // 初始化菜单栏媒体部分
    void initMediaMenuBar();
    // 初始化菜单栏视频部分
    void initVideoMenuBar();
    // 初始化菜单栏音频部分
    void initAudioMenuBar();
    // 初始化菜单栏设置部分
    void initSettingMenuBar();
    // 初始化更多菜单栏
    void initMoreMenuBar();
    // 初始化帮助菜单栏
    void initHelpMenuBar();

    // 显示播放模式图标
    void showPlayModeIcon(int mode);

    // 显示播放记录
    void showPlayRecord(CRecordWidget * widget);

    // 更新鼠标形状
    void updateCursorShape(const QPoint & pt);

    // 处理特有参数
    bool processSpecs(xplayer_specs_t & specs);

    // 播放
    void play(const std::string & url);
    // 
    void cleanup();
    // 加载配置
    bool loadConfig();
    // 卸载配置
    void unloadConfig();
    // 全屏切换
    void toggleFullScreen();
    // 获取显示区域大小
    void getDisplaySize(int & width, int & height);

private:
    Ui::XPlayerClass ui;

    CSliderWidget * m_pVolumeWidget = nullptr;
    QTimer * m_tmVolume = nullptr;

    // 边界
    uint32_t m_uiEdge = 0u;
    QPoint m_ptStart;
    QRect m_recStart;
    bool m_blPressed = false;
    std::atomic_bool m_blSeek = { false };

    // 视频
    QMenu * m_pmnuVideoTracks = nullptr;
    QActionGroup * m_grpVideoTracks = nullptr;
    QActionGroup * m_grpVideoDecoders = nullptr;
    QActionGroup * m_grpVideoRenderers = nullptr;

    // 音频
    QMenu * m_pmnuAudioTracks = nullptr;
    QActionGroup * m_grpAudioTracks = nullptr;
    QActionGroup * m_grpAudioDevices = nullptr;

    // 更多菜单栏
    QMenu * m_pmnuMore = nullptr;

    CRecordWidget * m_pVodWidget = nullptr;
    CRecordWidget * m_pLiveWidget = nullptr;
    CSpeedWidget * m_pSpeedWidget = nullptr;

    // 是否全屏
    bool m_blFullScreen = false;
    // 
    QWidget * m_wndScreenParent = nullptr;

    std::shared_ptr<CXPlayerSource> m_ptrContext = nullptr;

    int m_iTid = -1;
};
