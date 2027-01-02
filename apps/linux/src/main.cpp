#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QMap>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QAudioDevice>
#include <QAudioOutput>
#include <QFileDialog>
#include <QFileInfo>
#include <QHash>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLocale>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QSaveFile>
#include <QScreen>
#include <QSoundEffect>
#include <QStandardPaths>
#include <QPalette>
#include <QStyleHints>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QWheelEvent>
#include <QWindow>
#include <QWidget>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <functional>
#include <vector>

using Clock = std::chrono::steady_clock;

static qint64 EpochMs() {
    return QDateTime::currentMSecsSinceEpoch();
}
static QString FormatMain(qint64 ms) {
    qint64 s = (ms / 1000) % 60, m = (ms / 60000) % 60, h = ms / 3600000;
    return QString::asprintf("%02lld:%02lld:%02lld", (long long)h,
                             (long long)m, (long long)s);
}
static QString FormatCentis(qint64 ms) {
    return QString::asprintf(".%02lld", (long long)((ms / 10) % 100));
}
static QString FormatFull(qint64 ms) { return FormatMain(ms) + FormatCentis(ms); }

struct Palette {
    QColor bg, surface, border, text, secondary, tertiary;
    QColor primaryBg, primaryText, primaryHover, track, dot, hoverBg;
    QColor green, red;
};
static Palette GetPalette(bool dark) {
    Palette p;
    if (dark) {
        p.bg = QColor(0, 0, 0);            p.surface = QColor(10, 10, 10);
        p.border = QColor(38, 38, 38);     p.text = QColor(237, 237, 237);
        p.secondary = QColor(161, 161, 161); p.tertiary = QColor(115, 115, 115);
        p.primaryBg = QColor(237, 237, 237); p.primaryText = QColor(0, 0, 0);
        p.primaryHover = QColor(204, 204, 204); p.track = QColor(38, 38, 38);
        p.dot = QColor(255, 255, 255, 46); p.hoverBg = QColor(26, 26, 26);
        p.green = QColor(80, 227, 194);    p.red = QColor(255, 99, 99);
    } else {
        p.bg = QColor(250, 250, 250);      p.surface = QColor(255, 255, 255);
        p.border = QColor(234, 234, 234);  p.text = QColor(0, 0, 0);
        p.secondary = QColor(102, 102, 102); p.tertiary = QColor(153, 153, 153);
        p.primaryBg = QColor(0, 0, 0);     p.primaryText = QColor(255, 255, 255);
        p.primaryHover = QColor(51, 51, 51); p.track = QColor(234, 234, 234);
        p.dot = QColor(0, 0, 0, 30);       p.hoverBg = QColor(245, 245, 245);
        p.green = QColor(0, 150, 110);     p.red = QColor(220, 38, 38);
    }
    return p;
}

static QByteArray BuildAlarmWav(int soundId) {
    struct Note { double freq; double seconds; };
    struct Melody {
        const Note* notes; int count;
        double gap, decay, amp, harm2, harm3, tail;
    };
    static const Note classic[] = {
        {659.25, 0.16}, {783.99, 0.16}, {987.77, 0.34}, {880.00, 0.16},
        {783.99, 0.16}, {659.25, 0.46}, {587.33, 0.16}, {659.25, 0.72},
    };
    static const Note dawn[] = {
        {523.25, 0.18}, {659.25, 0.18}, {783.99, 0.18}, {1046.50, 0.50},
        {783.99, 0.18}, {659.25, 0.18}, {1046.50, 0.65},
    };
    static const Note playful[] = {
        {440.00, 0.12}, {523.25, 0.12}, {659.25, 0.12}, {880.00, 0.20},
        {783.99, 0.12}, {659.25, 0.12}, {587.33, 0.12}, {659.25, 0.38},
    };
    static const Note calm[] = {
        {329.63, 0.40}, {493.88, 0.40}, {659.25, 0.60}, {587.33, 0.40},
        {493.88, 0.85},
    };
    static const Melody melodies[4] = {
        {classic, 8, 0.045, 3.2, 0.52, 0.45, 0.18, 0.6},
        {dawn,    7, 0.060, 2.0, 0.48, 0.30, 0.08, 0.6},
        {playful, 8, 0.030, 5.5, 0.55, 0.35, 0.10, 0.5},
        {calm,    5, 0.070, 1.6, 0.46, 0.22, 0.05, 0.7},
    };
    const Melody& mel = melodies[std::clamp(soundId, 0, 3)];
    const int sampleRate = 48000;
    std::vector<double> mono;
    for (int n = 0; n < mel.count; ++n) {
        const Note& note = mel.notes[n];
        int count = int(note.seconds * sampleRate);
        double attackSec = 0.015;
        double releaseSec = std::min(0.060, note.seconds * 0.35);
        for (int i = 0; i < count; ++i) {
            double tt = double(i) / sampleRate;
            double attack = tt >= attackSec ? 1.0
                : 0.5 - 0.5 * std::cos(M_PI * tt / attackSec);
            double remain = note.seconds - tt;
            double release = remain >= releaseSec ? 1.0
                : 0.5 + 0.5 * std::cos(M_PI * (1.0 - remain / releaseSec));
            double envelope = attack * release *
                              std::exp(-mel.decay * tt / note.seconds);
            double wave = std::sin(2 * M_PI * note.freq * tt)
                        + mel.harm2 * std::sin(4 * M_PI * note.freq * tt)
                        + mel.harm3 * std::sin(6 * M_PI * note.freq * tt);
            mono.push_back(mel.amp * envelope * wave /
                           (1.0 + mel.harm2 + mel.harm3));
        }
        mono.insert(mono.end(), int(mel.gap * sampleRate), 0.0);
    }
    mono.insert(mono.end(), int(mel.tail * sampleRate), 0.0);
    double peak = 0.0;
    for (double v : mono) peak = std::max(peak, std::abs(v));
    double gain = peak > 0.0 ? 0.80 / peak : 1.0;
    std::vector<qint16> samples;
    samples.reserve(mono.size() * 2);
    for (double v : mono) {
        qint16 q = qint16(std::clamp(v * gain, -1.0, 1.0) * 32767);
        samples.push_back(q);
        samples.push_back(q);
    }
    QByteArray wav;
    auto put32 = [&](quint32 v) { wav.append(reinterpret_cast<const char*>(&v), 4); };
    auto put16 = [&](quint16 v) { wav.append(reinterpret_cast<const char*>(&v), 2); };
    quint32 dataBytes = quint32(samples.size() * 2);
    wav.append("RIFF"); put32(36 + dataBytes); wav.append("WAVEfmt ");
    put32(16); put16(1); put16(2); put32(sampleRate); put32(sampleRate * 4);
    put16(4); put16(16); wav.append("data"); put32(dataBytes);
    wav.append(reinterpret_cast<const char*>(samples.data()), int(dataBytes));
    return wav;
}

enum BtnId {
    BTN_NONE = 0, BTN_THEME, BTN_MAX, BTN_LAP, BTN_MAIN,
    BTN_RESTART, BTN_RESET, BTN_CLEAR_LAPS,
    BTN_GITHUB, BTN_MODE_SW, BTN_MODE_TIMER, BTN_ALARM_TOGGLE,
    BTN_SOUND, BTN_FIELD_H, BTN_FIELD_M, BTN_FIELD_S,
    BTN_HELP, BTN_HELP_CLOSE, BTN_LANG, BTN_CLOSE, BTN_MIN,
    BTN_MODE_POMO, BTN_SKIP, BTN_POMO_FIELD_FOCUS, BTN_POMO_FIELD_BREAK,
    BTN_POMO_INFO, BTN_POMO_INFO_CLOSE, BTN_SESSION_PILL, BTN_RANKING,
    BTN_SOUND_CLOSE, BTN_SOUND_CHOOSE,
    BTN_SOUND_ROW0, BTN_SOUND_ROW1, BTN_SOUND_ROW2, BTN_SOUND_ROW3,
    BTN_SOUND_ROW4,
    BTN_SOUND_PLAY0, BTN_SOUND_PLAY1, BTN_SOUND_PLAY2, BTN_SOUND_PLAY3,
    BTN_SOUND_PLAY4, BTN_SESSION_INFO,
    BTN_LANG_ROW0, BTN_LANG_ROW1, BTN_LANG_ROW2, BTN_LANG_ROW3,
    BTN_LANG_ROW4, BTN_LANG_ROW5, BTN_MINI, BTN_MINI_PLAY,
    BTN_MINI_EXIT, BTN_MINI_CLOSE
};
enum AppMode { MODE_STOPWATCH = 0, MODE_TIMER = 1, MODE_POMODORO = 2 };
enum PomoPhase { PHASE_FOCUS = 0, PHASE_BREAK = 1, PHASE_LONG_BREAK = 2 };

struct Session {
    QString name;
    qint64 totalMs = 0;
    qint64 starts = 0;
    QMap<QString, qint64> days;
};
enum SessUi { SESS_NONE = 0, SESS_DROPDOWN, SESS_EDIT,
              SESS_DELETE, SESS_INFO, SESS_RANKING };

struct Layout {
    qreal pad, titleH;
    QRectF sessionPill, sessionInfoBtn, rankingBtn;
    QRectF themeBtn, minBtn, maxBtn, closeBtn, helpBtn, langBtn, githubLink;
    QRectF miniBtn, miniPlayBtn, miniExitBtn, miniCloseBtn;
    QRectF modeSeg, modeSwBtn, modeTimerBtn, modePomoBtn, ring;
    QRectF lapBtn, resetBtn, mainBtn, restartBtn, skipBtn;
    QRectF chipA, chipB;
    QRectF lapsCard, clearLapsBtn, fieldRect[3], pomoFieldRect[2];
    QRectF soundCard, soundCloseBtn, soundAlarmRow, soundChooseBtn;
    QRectF soundRow[5], soundPlay[5], soundNoteRect;
    QRectF pomoInfoLink, pomoInfoCard, pomoInfoCloseBtn;
    QRectF helpCard, helpCloseBtn;
};

class StudyTimer : public QWidget {
public:
    explicit StudyTimer(bool demo = false) : m_demo(demo) {
        setWindowTitle(QStringLiteral("Study Timer"));
        setWindowIcon(QIcon(QStringLiteral(":/study-timer.svg")));
        setMinimumSize(380, 560);
        resize(460, 700);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_InputMethodEnabled, true);

        #if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        m_dark = QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
#else
        m_dark = QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
#endif

        switch (QLocale::system().language()) {
            case QLocale::Portuguese: m_lang = 1; break;
            case QLocale::Spanish: m_lang = 2; break;
            case QLocale::French: m_lang = 3; break;
            case QLocale::German: m_lang = 4; break;
            case QLocale::Italian: m_lang = 5; break;
            default: m_lang = 0; break;
        }
        loadState();
        if (!demo) {
            QRect avail = QGuiApplication::primaryScreen()
                              ? QGuiApplication::primaryScreen()->availableGeometry()
                              : QRect(0, 0, 1280, 800);
            if (m_hasSavedSize) {
                resize(m_savedSize);
            } else {

                int w = qMin(qRound(avail.width() * 0.75), 1100);
                int h = qMin(qRound(avail.height() * 0.85), 920);
                w = qBound(qMin(380, avail.width()), w, avail.width());
                h = qBound(qMin(560, avail.height()), h, avail.height());
                resize(w, h);
            }
            move(avail.center() - QPoint(width() / 2, height() / 2));
        }
        if (demo) {
            m_dark = true; m_lang = 0; m_helpOpen = false;
            m_accumMs = 754321; m_running = false;
            m_laps = {61230, 121450, 179980, 243210};
            m_lapSessions = {QStringLiteral("Biologia"),
                             QStringLiteral("Biologia"),
                             QString::fromUtf8("Matemática"),
                             QStringLiteral("*")};
            m_timerDurationMs = m_timerRemainingMs = 25LL * 60 * 1000;
            m_timerRunning = false; m_timerFinished = false;
            m_pomoPhase = PHASE_FOCUS; m_pomoCycle = 2;
            m_pomoRemainingMs = (18LL * 60 + 24) * 1000;
            m_pomoRunning = false;

            m_sessions.clear();
            Session math; math.name = QString::fromUtf8("Matemática");
            math.totalMs = 5LL * 3600 * 1000;
            math.days[QDate::currentDate().toString(Qt::ISODate)] =
                2LL * 3600 * 1000;
            math.days[QDate::currentDate().addDays(-1).toString(Qt::ISODate)] =
                3LL * 3600 * 1000;
            Session bio; bio.name = QStringLiteral("Biologia");
            m_sessions = {math, bio};
            m_activeSession = 0;
            m_sessUi = SESS_NONE;
            m_alarmOn = true; m_alarmSound = 0;
            m_alarmCustomFile.clear(); m_alarmCustomName.clear();
            m_soundOpen = false; m_soundNote.clear();
        }

        m_transTimer = new QTimer(this);
        m_transTimer->setInterval(16);
        connect(m_transTimer, &QTimer::timeout, this, [this] {
            if (transEase() >= 1) {
                m_transTimer->stop();
                m_transFrom = -1;
                m_transOld = QPixmap();
                m_transNew = QPixmap();
            }
            update();
        });

        m_hoverTimer = new QTimer(this);
        m_hoverTimer->setInterval(16);
        connect(m_hoverTimer, &QTimer::timeout, this, [this] {
            qint64 now = EpochMs();
            qreal dt = m_hoverLastMs ? qreal(now - m_hoverLastMs) : 16;
            m_hoverLastMs = now;
            qreal rate = 1 - std::exp(-dt / 45.0);
            bool busy = false;
            for (int id : {BTN_LAP, BTN_MAIN, BTN_RESTART, BTN_SKIP,
                           BTN_RESET}) {
                qreal target = !buttonEnabled(id) ? 0
                               : m_pressed == id ? -0.4
                               : m_hover == id ? 1 : 0;
                qreal& amt = m_btnAmt[id];
                amt += (target - amt) * rate;
                if (std::abs(target - amt) < 0.002) amt = target;
                else busy = true;
            }
            if (!busy) { m_hoverTimer->stop(); m_hoverLastMs = 0; }
            Layout L = computeLayout();
            QRectF row = L.lapBtn.united(L.mainBtn).united(L.restartBtn);
            if (!L.skipBtn.isEmpty()) row = row.united(L.skipBtn);
            update(row.adjusted(-14, -14, 14, 14).toAlignedRect());
        });

        m_tick = new QTimer(this);
        m_tick->setInterval(33);
        connect(m_tick, &QTimer::timeout, this, [this] { onTick(); });
        refreshTimer();

        m_miniSaveTimer = new QTimer(this);
        m_miniSaveTimer->setSingleShot(true);
        connect(m_miniSaveTimer, &QTimer::timeout, this,
                [this] { saveState(); });

        m_copiedTimer = new QTimer(this);
        m_copiedTimer->setSingleShot(true);
        connect(m_copiedTimer, &QTimer::timeout, this, [this] {
            m_copiedIdx = -1;
            update();
        });

        m_editBlinkTimer = new QTimer(this);
        m_editBlinkTimer->setInterval(530);
        connect(m_editBlinkTimer, &QTimer::timeout, this, [this] {
            if (m_sessUi == SESS_EDIT) {
                m_editBlink = !m_editBlink;
                update();
            }
        });

        m_alarmLimit = new QTimer(this);
        m_alarmLimit->setSingleShot(true);
        connect(m_alarmLimit, &QTimer::timeout, this, [this] {
            stopAlarmSound();
        });

        if (m_timerExpiredWhileClosed && !demo)
            QTimer::singleShot(0, this, [this] { finishTimer(); });
    }

    void setDemoMode(int mode) { m_mode = mode; update(); }
    void setDemoHover() {
        m_hover = BTN_MAIN;
        m_btnAmt[BTN_MAIN] = 1;
        update();
    }
    void setDemoTransition() {
        m_transOld = grab();
        m_mode = MODE_TIMER;
        m_transFrom = -1;
        m_transNew = grab();
        m_transFrom = MODE_STOPWATCH;
        m_transFrozen = 0.5;
        update();
    }
    double benchPaint() {
        resize(1600, 1000);
        show();
        QCoreApplication::processEvents();
        Layout L = computeLayout();
        QRect ring = L.ring.adjusted(-6, -6, 6, 6).toAlignedRect();
        const int frames = 120;
        QElapsedTimer t;
        t.start();
        for (int i = 0; i < frames; ++i) repaint(ring);
        double ringMs = double(t.elapsed()) / frames;
        t.restart();
        for (int i = 0; i < frames; ++i) repaint();
        double fullMs = double(t.elapsed()) / frames;
        qInfo("paint ring-tick: %.2f ms, full: %.2f ms (1600x1000)",
              ringMs, fullMs);
        return ringMs;
    }
    double benchTransition() {
        setDemoTransition();
        const int frames = 60;
        QElapsedTimer t;
        t.start();
        for (int i = 0; i < frames; ++i) {
            m_transFrozen = qreal(i) / frames;
            repaint();
        }
        return double(t.elapsed()) / frames;
    }
    void setDemoLight() { m_dark = false; update(); }
    void setDemoMaximized() { m_demoMaximized = true; update(); }
    void setDemoPomoInfo(bool pt) {
        m_mode = MODE_POMODORO; m_lang = pt ? 1 : 0;
        m_pomoInfoOpen = true; update();
    }
    void setDemoSessions() { m_sessUi = SESS_DROPDOWN; update(); }
    void setDemoSessionEdit() {
        m_lang = 1;
        sessOpenEdit(-1, SESS_NONE);
        m_editText = QString::fromUtf8("Matemática");
        m_editAnchor = 4;
        m_editCaret = 8;
        m_editBlink = true;
        update();
    }
    bool testTextInput() {
        sessOpenEdit(-1, SESS_NONE);
        auto key = [this](int k, const QString& txt = QString(),
                          Qt::KeyboardModifiers mod = Qt::NoModifier) {
            QKeyEvent e(QEvent::KeyPress, k, mod, txt);
            keyPressEvent(&e);
        };
        editInsert(QString::fromUtf8("Matemtica"));
        key(Qt::Key_Left); key(Qt::Key_Left); key(Qt::Key_Left); key(Qt::Key_Left);
        QInputMethodEvent ime;
        ime.setCommitString(QString::fromUtf8("á"));
        inputMethodEvent(&ime);
        bool ok = m_editText == QString::fromUtf8("Matemática") &&
                  m_editCaret == 6;
        key(Qt::Key_Home);
        key(Qt::Key_Right, QString(), Qt::ShiftModifier);
        key(Qt::Key_Right, QString(), Qt::ShiftModifier);
        ok = ok && editSelStart() == 0 && editSelEnd() == 2;
        key(Qt::Key_C, QString(), Qt::ControlModifier);
        ok = ok && QGuiApplication::clipboard()->text() ==
                       QStringLiteral("Ma");
        key(Qt::Key_Delete);
        ok = ok && m_editText == QString::fromUtf8("temática");
        key(Qt::Key_A, QString(), Qt::ControlModifier);
        key(Qt::Key_V, QString(), Qt::ControlModifier);
        ok = ok && m_editText == QStringLiteral("Ma");
        qInfo("test-textinput: %s text=%s caret=%d clip=%s", ok ? "PASS" : "FAIL", qPrintable(m_editText), m_editCaret, qPrintable(QGuiApplication::clipboard()->text()));
        return ok;
    }
    bool testAudio() {
        auto pump = [](int ms) {
            QElapsedTimer timer;
            timer.start();
            while (timer.elapsed() < ms) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                QThread::msleep(5);
            }
        };
        QStringList plugins;
        for (const QString& path : QCoreApplication::libraryPaths()) {
            for (const char* name : {"libffmpegmediaplugin.so",
                                     "libgstreamermediaplugin.so"}) {
                QString full = path + "/multimedia/" + name;
                if (QFileInfo::exists(full)) plugins << full;
            }
        }
        qInfo("test-audio: backend=%s outputs=%lld default=%s plugins=%s",
              qPrintable(qEnvironmentVariable("QT_MEDIA_BACKEND")),
              (long long)QMediaDevices::audioOutputs().size(),
              qPrintable(QMediaDevices::defaultAudioOutput().description()),
              qPrintable(plugins.join(",")));
        playSound(0, 1, false, true);
        int firstStage = m_playStage;
        pump(1500);
        qInfo("test-audio: preview stage=%d->%d active=%d effectStatus=%d "
              "effectPlaying=%d playerState=%d playerStatus=%d "
              "playerError=%d path=%s",
              firstStage, m_playStage, int(m_playActive),
              m_effect ? int(m_effect->status()) : -1,
              m_effect ? int(m_effect->isPlaying()) : -1,
              m_player ? int(m_player->playbackState()) : -1,
              m_player ? int(m_player->mediaStatus()) : -1,
              m_player ? int(m_player->error()) : -1,
              qPrintable(m_playPath));
        bool wavOk = QFileInfo::exists(m_playPath) &&
                     QFileInfo(m_playPath).size() > 100000;
        bool chainOk = (firstStage == 0 || firstStage == 1) &&
                       (m_playStage == 0 || m_playStage == 1 ||
                        m_playStage == 2);
        stopAlarmSound();
        pump(100);
        bool stopOk = !m_playActive && m_playStage == 2;
        playSound(1, 2, false, false);
        pump(900);
        qInfo("test-audio: count2 stage=%d active=%d left=%d times=%d",
              m_playStage, int(m_playActive), m_playLeft, m_playTimes);
        stopAlarmSound();
        playSound(2, 1, true, false);
        pump(900);
        qInfo("test-audio: loop stage=%d active=%d loop=%d",
              m_playStage, int(m_playActive), int(m_playLoop));
        bool loopOk = m_playLoop;
        stopAlarmSound();
        pump(100);
        stopOk = stopOk && !m_playActive && !m_playLoop;
        playSound(4, 1, false, true);
        pump(900);
        qInfo("test-audio: custom stage=%d active=%d custom=%d fellBack=%d",
              m_playStage, int(m_playActive), int(m_playCustom),
              int(m_playFellBack));
        stopAlarmSound();
        bool ok = wavOk && chainOk && stopOk && loopOk;
        qInfo("test-audio: %s", ok ? "PASS" : "FAIL");
        return ok;
    }
    void setDemoSessionInfo() {
        m_sessReturnUi = SESS_NONE; m_sessUi = SESS_INFO;
        m_infoScroll = 0; update();
    }
    void setDemoPt() { m_lang = 1; update(); }

    void setDemoLang(int lang) {
        m_lang = std::clamp(lang, 0, 5); update();
    }
    void setDemoLangMenu() { m_langMenu = true; update(); }
    void setDemoLongSession() {
        m_lang = 1;
        if (m_sessions.empty()) m_sessions.push_back(Session());
        m_sessions[0].name =
            QString::fromUtf8("Concurso de cachorro");
        m_activeSession = 0;
        m_sessUi = SESS_NONE;
        update();
    }
    void setDemoRankingExport() {
        setDemoRanking();
        m_exportMenu = true;
        update();
    }
    void setDemoHelp() { m_helpOpen = true; update(); }
    void setDemoMini() { enterMini(); }
    void setDemoSound() {
        m_mode = MODE_TIMER; m_soundOpen = true; update();
    }
    void setDemoRanking() {

        auto day = [](int ago) {
            return QDate::currentDate().addDays(-ago).toString(Qt::ISODate);
        };
        auto seed = [&](Session& se, const std::vector<qint64>& minutes,
                        qint64 starts) {
            se.days.clear();
            se.totalMs = 0;
            for (int i = 0; i < 7; ++i) {
                qint64 ms = minutes[size_t(i)] * 60 * 1000;
                if (ms > 0) se.days[day(6 - i)] = ms;
                se.totalMs += ms;
            }
            se.starts = starts;
        };
        if (m_sessions.size() >= 2) {
            seed(m_sessions[0], {45, 80, 0, 120, 70, 150, 120}, 12);
            seed(m_sessions[1], {0, 30, 0, 0, 50, 24, 13}, 4);
        }
        if (m_sessions.size() < 3) {
            Session port;
            port.name = QString::fromUtf8("Português");
            m_sessions.push_back(port);
        }
        seed(m_sessions[2], {0, 0, 25, 0, 0, 13, 18}, 2);
        m_activeSession = 0;
        m_sessScroll = 0;
        m_sessUi = SESS_RANKING;
        update();
    }
    void setDemoRankingPeriod(int period) {

        setDemoRanking();
        m_chartPeriod = std::clamp(period, 0, 3);
        for (size_t i = 0; i < m_sessions.size(); ++i) {
            Session& se = m_sessions[i];
            for (int ago = 7; ago < 365; ++ago) {
                if ((ago + int(i) * 3) % 5 == 0) continue;
                int v = (ago * 37 + int(i) * 53) % 90;
                double recent = double(365 - ago) / 365.0;
                qint64 minutes = qint64((25 + v) * (0.35 + 0.65 * recent))
                                 - qint64(i) * 18;
                if (minutes <= 0) continue;
                qint64 ms = minutes * 60 * 1000;
                se.days[QDate::currentDate().addDays(-ago)
                            .toString(Qt::ISODate)] = ms;
                se.totalMs += ms;
            }
        }
        update();
    }
    void setDemoRankingTip() {
        setDemoRanking();
        m_chartTipBucket = 6;
        m_chartTipSession = 2;
        m_chartTipPos = QPointF(-1, -1);
        m_chartTipPinned = true;
        update();
    }
    void setDemoRankingMany() {
        static const char* kNames[] = {
            "Matemática", "Biologia", "Português", "História",
            "Geografia", "Física", "Química", "Inglês",
            "Redação", "Informática"};
        m_sessions.clear();
        for (int i = 0; i < 10; ++i) {
            Session se;
            se.name = QString::fromUtf8(kNames[i]);
            se.starts = 18 - i;
            for (int d = 0; d < 7; ++d) {
                int minutes = 150 - i * 14 - ((d * 17 + i * 29) % 55) -
                              (d == 2 ? 40 : 0);
                if (minutes <= 0) continue;
                qint64 ms = qint64(minutes) * 60 * 1000;
                se.days[QDate::currentDate().addDays(-(6 - d))
                            .toString(Qt::ISODate)] = ms;
                se.totalMs += ms;
            }
            m_sessions.push_back(se);
        }
        m_activeSession = 0;
        m_sessScroll = 0;
        m_sessUi = SESS_RANKING;
        update();
    }
    void setDemoRankingEmpty() {
        m_sessions.clear();
        m_activeSession = -1;
        m_sessScroll = 0;
        m_sessUi = SESS_RANKING;
        update();
    }

    void printSessions() const {
        for (const Session& se : m_sessions)
            qInfo("session %s total=%lld today=%lld starts=%lld "
                  "formatted=%s days=%lld",
                  qPrintable(se.name), (long long)se.totalMs,
                  (long long)sessTodayMs(se), (long long)se.starts,
                  qPrintable(sessFormatMs(se.totalMs)),
                  (long long)se.days.size());
        qInfo("active=%d ask=%d", m_activeSession, m_sessionAsk ? 1 : 0);
        for (size_t i = 0; i < m_laps.size(); ++i)
            qInfo("marker %d total=%lld session=%s", int(i) + 1,
                  (long long)m_laps[i],
                  qPrintable(markerSessionLabel(int(i))));
    }

    void testSessionsSetup() {
        int failures = 0;
        auto check = [&failures](bool ok, const char* what) {
            qInfo("check %s: %s", what, ok ? "PASS" : "FAIL");
            if (!ok) ++failures;
        };

        check(sessFormatMs(0) == QStringLiteral("0h 00m 00s"),
              "format zero");
        check(sessFormatMs(5LL * 3600 * 1000) ==
                  QStringLiteral("5h 00m 00s"),
              "format 5h");
        check(sessFormatMs((12LL * 60 + 34) * 1000) ==
                  QStringLiteral("0h 12m 34s"),
              "format 12m34s");

        Session oldSe;
        check(sessParseLine(
                  QStringLiteral("Biologia|123000|2020-01-02:60000,"
                                 "2026-12-29:63000"),
                  oldSe) &&
                  oldSe.totalMs == 123000 && oldSe.starts == 0 &&
                  oldSe.days.size() == 2 &&
                  oldSe.days.value(QStringLiteral("2020-01-02")) == 60000,
              "old-format line parses");
        Session oldEmpty;
        check(sessParseLine(QStringLiteral("Biologia|0|"), oldEmpty) &&
                  oldEmpty.starts == 0 && oldEmpty.days.isEmpty(),
              "old-format empty days parses");

        Session newSe;
        check(sessParseLine(
                  QStringLiteral("Matem%C3%A1tica|18000000|7|"
                                 "2026-12-29:7200000"),
                  newSe) &&
                  newSe.starts == 7 && newSe.totalMs == 18000000 &&
                  newSe.days.size() == 1,
              "new-format line parses");

        {
            Session many;
            many.name = QStringLiteral("ManyDays");
            QDate base(2020, 1, 1);
            for (int i = 0; i < 500; ++i)
                many.days[base.addDays(i).toString(Qt::ISODate)] = 1000;
            m_sessions = {many};
            qint64 now = EpochMs();
            sessCreditInterval(now - 60000, now, 0);
            check(m_sessions[0].days.size() >= 500 &&
                      m_sessions[0].days.contains(
                          QStringLiteral("2020-01-01")),
                  "no pruning of old days");
        }

        {
            Session wa; wa.name = QString::fromUtf8("Matemática; avançada");
            wa.starts = 3; wa.totalMs = (3LL * 3600 + 30 * 60) * 1000;
            Session wb; wb.name = QStringLiteral("Biologia");
            wb.starts = 1; wb.totalMs = (3600LL + 15 * 60) * 1000;
            auto key = [](int ago) {
                return QDate::currentDate().addDays(-ago)
                    .toString(Qt::ISODate);
            };
            wa.days[key(0)] = 2LL * 3600 * 1000;
            wa.days[key(1)] = 3600LL * 1000;
            wa.days[key(6)] = 30LL * 60 * 1000;
            wa.days[key(7)] = 9LL * 3600 * 1000;
            wb.days[key(0)] = 30LL * 60 * 1000;
            wb.days[key(3)] = 45LL * 60 * 1000;
            m_sessions = {wa, wb};
            m_activeSession = -1; m_sessCounting = false;
            auto week = sessWeekSegments();
            qint64 totals[7] = {};
            for (int d = 0; d < 7; ++d)
                for (qint64 v : week[size_t(d)]) totals[d] += v;
            check(week.size() == 7 && totals[0] == 30LL * 60 * 1000 &&
                      totals[3] == 45LL * 60 * 1000 &&
                      totals[5] == 3600LL * 1000 &&
                      totals[6] == (2LL * 3600 + 30 * 60) * 1000 &&
                      week[6][0] == 2LL * 3600 * 1000 &&
                      week[6][1] == 30LL * 60 * 1000,
                  "weekly chart aggregation");
            auto sums = sessRankingTotals();
            check(sums.first == (4LL * 3600 + 45 * 60) * 1000 &&
                      sums.second == (2LL * 3600 + 30 * 60) * 1000,
                  "ranking Total row sums");
            m_lang = 0;
            QString csv = sessSessionsCsv();
            check(csv.startsWith(QStringLiteral(
                      "Date;Session;Time;Starts\n")) &&
                      csv.contains(key(6) +
                          QString::fromUtf8(
                              ";\"Matemática; avançada\";00:30:00;\n")) &&
                      csv.contains(QString::fromUtf8(
                          "\nTotal;\"Matemática; avançada\";"
                          "03:30:00;3\n")) &&
                      csv.contains(QStringLiteral(
                          "Total;Biologia;01:15:00;1\n")) &&
                      csv.indexOf(key(6)) < csv.indexOf(key(0)),
                  "sessions CSV content EN");
            m_lang = 1;
            check(sessSessionsCsv().startsWith(QString::fromUtf8(
                      "Data;Sessão;Tempo;Inícios\n")),
                  "sessions CSV header PT");
            m_lang = 2;
            check(sessSessionsCsv().startsWith(QString::fromUtf8(
                      "Fecha;Sesión;Tiempo;Inicios\n")) &&
                      sessSessionsCsv().contains(
                          QString::fromUtf8("\nTotal;Biologia;")),
                  "sessions CSV header ES");
            m_lang = 4;
            check(sessSessionsCsv().startsWith(QStringLiteral(
                      "Datum;Sitzung;Zeit;Starts\n")) &&
                      sessSessionsCsv().contains(
                          QStringLiteral("\nGesamt;Biologia;")),
                  "sessions CSV header DE");
            m_lang = 1;

            m_sessions[1].days[key(400)] = 5LL * 3600 * 1000;
            auto bucketTotal = [](const std::vector<qint64>& segs) {
                qint64 t = 0;
                for (qint64 v : segs) t += v;
                return t;
            };
            std::vector<QDate> starts;
            auto d30 = sessChartSegments(1, &starts);
            check(d30.size() == 30 &&
                      starts.size() == 30 &&
                      starts[29] == QDate::currentDate() &&
                      bucketTotal(d30[29]) ==
                          (2LL * 3600 + 30 * 60) * 1000 &&
                      bucketTotal(d30[23]) == 30LL * 60 * 1000 &&
                      bucketTotal(d30[22]) == 9LL * 3600 * 1000 &&
                      d30[29][0] == 2LL * 3600 * 1000 &&
                      d30[29][1] == 30LL * 60 * 1000,
                  "chart 30 days aggregation");
            auto w13 = sessChartSegments(2, &starts);
            check(w13.size() == 13 &&
                      bucketTotal(w13[12]) ==
                          (4LL * 3600 + 45 * 60) * 1000 &&
                      bucketTotal(w13[11]) == 9LL * 3600 * 1000,
                  "chart 3 months weekly aggregation");
            auto m12 = sessChartSegments(3, &starts);
            qint64 yearSum = 0;
            for (const auto& segs : m12) yearSum += bucketTotal(segs);
            QDate today = QDate::currentDate();
            check(m12.size() == 12 &&
                      starts[11] == QDate(today.year(), today.month(), 1) &&
                      yearSum == (13LL * 3600 + 45 * 60) * 1000 &&
                      m12[11][0] >= 2LL * 3600 * 1000 &&
                      m12[11][1] >= 30LL * 60 * 1000,
                  "chart 1 year monthly aggregation");
            check(sessChartPeriodLabel(1) ==
                      QString::fromUtf8("Últimos 30 dias") &&
                      sessChartPeriodLabel(3) ==
                      QString::fromUtf8("Último 1 ano"),
                  "chart period labels PT");
            m_lang = 2;
            check(sessChartPeriodLabel(0) ==
                      QString::fromUtf8("Últimos 7 días") &&
                      T("Help", "Ajuda") == QStringLiteral("Ayuda") &&
                      T("No such string", "x") ==
                          QStringLiteral("No such string"),
                  "period label + T lookup/fallback ES");
            check(langFromPersistCode(QStringLiteral("en")) == 0 &&
                      langFromPersistCode(QStringLiteral("pt")) == 1 &&
                      langFromPersistCode(QStringLiteral("es")) == 2 &&
                      langFromPersistCode(QStringLiteral("fr")) == 3 &&
                      langFromPersistCode(QStringLiteral("de")) == 4 &&
                      langFromPersistCode(QStringLiteral("it")) == 5 &&
                      langFromPersistCode(QStringLiteral("xx")) == -1 &&
                      QString::fromLatin1(langPersistCode(2)) ==
                          QStringLiteral("es"),
                  "lang persist codes round-trip");
            m_lang = 0;
            check(sessChartPeriodLabel(0) ==
                      QStringLiteral("Last 7 days") &&
                      sessChartPeriodLabel(2) ==
                      QStringLiteral("Last 3 months"),
                  "chart period labels EN");
        }
        m_sessions.clear();
        Session a; a.name = QString::fromUtf8("Matemática");
        Session b; b.name = QStringLiteral("Biologia");
        m_sessions = {a, b};
        selectSession(0);
        m_running = true; sessSync();
        m_sessLastMs -= 5LL * 3600 * 1000; sessSync();
        m_running = false; sessSync();
        selectSession(1);
        m_timerRunning = true; sessSync();
        m_sessLastMs -= 30LL * 60 * 1000; sessSync();
        m_timerRunning = false; sessSync();
        selectSession(-1);
        m_running = true; sessSync();
        m_sessLastMs -= 3600LL * 1000; sessSync();
        m_running = false; sessSync();
        selectSession(0);
        m_pomoPhase = PHASE_FOCUS; m_pomoRunning = true; sessSync();
        m_sessLastMs -= 25LL * 60 * 1000; sessSync();
        m_pomoPhase = PHASE_BREAK; sessSync();
        m_sessLastMs -= 5LL * 60 * 1000; sessSync();
        m_pomoRunning = false; sessSync();
        check(m_sessions[0].starts == 0 && m_sessions[1].starts == 0,
              "manual counting does not count as user start");

        m_mode = MODE_STOPWATCH;
        m_pomoPhase = PHASE_FOCUS;
        toggleStartPause();
        check(m_sessions[0].starts == 1, "stopwatch start increments");
        toggleStartPause();
        check(m_sessions[0].starts == 1, "pause does not increment");
        toggleStartPause();
        check(m_sessions[0].starts == 2, "resume increments");
        toggleStartPause();
        m_mode = MODE_TIMER;
        m_timerDurationMs = m_timerRemainingMs = 25LL * 60 * 1000;
        m_timerFinished = false;
        toggleStartPause();
        check(m_sessions[0].starts == 3, "timer start increments");
        toggleStartPause();
        m_mode = MODE_POMODORO;
        m_pomoRemainingMs = pomoPhaseDurationMs();
        toggleStartPause();
        check(m_sessions[0].starts == 4, "pomodoro start increments");
        pomoSkip();
        check(m_sessions[0].starts == 4, "skip does not increment");

        pomoAdvancePhase();
        check(m_sessions[0].starts == 4,
              "auto phase change does not increment");
        m_pomoRunning = false; sessSync();

        selectSession(-1);
        m_mode = MODE_STOPWATCH;
        toggleStartPause();
        toggleStartPause();
        check(m_sessions[0].starts == 4 && m_sessions[1].starts == 0,
              "free start counts nowhere");

        selectSession(0);
        qint64 startsBefore = m_sessions[0].starts;
        restart();
        check(m_sessions[0].starts == startsBefore,
              "restart does not increment starts");
        addLap();
        m_laps.clear(); m_lapSessions.clear();
        m_running = false; sessSync();
        qint64 totalBefore = m_sessions[0].totalMs;
        resetAll();
        check(m_sessions[0].totalMs == totalBefore &&
                  m_sessions[0].starts == startsBefore,
              "reset/lap/clear never clear session time");

        m_laps.clear(); m_lapSessions.clear();
        m_running = false; m_accumMs = 60000;
        selectSession(1); addLap();
        selectSession(0); m_accumMs = 120000; addLap();
        selectSession(-1); m_accumMs = 180000; addLap();
        check(markerSessionLabel(0) == QStringLiteral("Biologia") &&
                  markerSessionLabel(1) ==
                      QString::fromUtf8("Matemática") &&
                  markerSessionLabel(2) == QStringLiteral("Free"),
              "marker records session at mark time");

        m_laps = {1000}; m_lapSessions.clear();
        selectSession(0); m_accumMs = 2000; addLap();
        check(markerSessionLabel(0).isEmpty() &&
                  markerSessionLabel(1) ==
                      QString::fromUtf8("Matemática"),
              "old marker has no session label");
        m_laps.clear(); m_lapSessions.clear(); m_accumMs = 0;
        saveState();
        printSessions();
        if (failures > 0)
            qFatal("test-sessions: %d check(s) FAILED", failures);
        qInfo("test-sessions: all checks PASS");
    }
protected:
    void closeEvent(QCloseEvent* e) override {
        if (m_mini) kwinSetKeepAbove(false);
        stopAlarmSound();
        if (!m_demo) saveState();
        QWidget::closeEvent(e);
    }
    void moveEvent(QMoveEvent* e) override {
        QWidget::moveEvent(e);
        if (m_mini && !m_miniTransition && !m_demo) {
            m_miniPos = pos();
            m_hasMiniPos = true;
            if (m_miniSaveTimer) m_miniSaveTimer->start(400);
        }
    }
    void resizeEvent(QResizeEvent* e) override {
        QWidget::resizeEvent(e);
        if (m_chartTipBucket >= 0) {
            if (m_chartTipPinned) m_chartTipPos = QPointF(-1, -1);
            else clearChartTip();
        }
        update();
    }

    qreal scale() const {

        qreal f = std::min(width() / 460.0, height() / 700.0);
        return std::max(0.75, std::min(f, 2.0));
    }
    Layout computeLayout() const {
        qreal s = scale(), w = width(), h = height();
        Layout L;
        L.pad = 24 * s; L.titleH = 48 * s;
        qreal btnY = 10 * s, btnH = 28 * s;

        L.closeBtn = QRectF(w - 12 * s - 32 * s, btnY, 32 * s, btnH);
        L.maxBtn  = QRectF(L.closeBtn.x() - 4 * s - 32 * s, btnY, 32 * s, btnH);
        L.minBtn   = QRectF(L.maxBtn.x() - 4 * s - 32 * s, btnY, 32 * s, btnH);
        L.miniBtn  = QRectF(L.minBtn.x() - 4 * s - 32 * s, btnY, 32 * s, btnH);
        L.themeBtn = QRectF(L.miniBtn.x() - 8 * s - 44 * s, btnY, 44 * s, btnH);
        L.miniCloseBtn = QRectF(w - 40, 8, 32, 28);
        L.miniExitBtn = QRectF(w - 76, 8, 32, 28);
        L.miniPlayBtn = QRectF((w - 150) / 2, h - 52, 150, 38);
        L.helpBtn  = QRectF(L.themeBtn.x() - 4 * s - 54 * s, btnY, 54 * s, btnH);

        L.langBtn  = QRectF(L.helpBtn.x() - 4 * s - 58 * s, btnY, 58 * s, btnH);

        qreal extraY = std::max(0.0, (h - 700 * s) / 2);

        QString pillLabel = T("Study session:", "Sessão de estudo:");
        while (pillLabel.endsWith(':') || pillLabel.endsWith(' '))
            pillLabel.chop(1);
        qreal labelW =
            QFontMetricsF(fontMedium(10.5 * s))
                .horizontalAdvance(pillLabel.toUpper()) +
            10 * s +
            QFontMetricsF(font(13 * s, true))
                .horizontalAdvance(activeSessionName());
        qreal rankW = 36 * s, infoBtnW = 32 * s, pillGap = 8 * s;
        qreal pillMax = std::max(200 * s,
                                 std::min(420 * s,
                                          w - 32 * s - infoBtnW - rankW -
                                              pillGap * 2));
        qreal pillW = std::clamp(labelW + 90 * s,
                                 std::min(250 * s, pillMax), pillMax);
        qreal groupW = pillW + pillGap + infoBtnW + pillGap + rankW;
        qreal groupX = (w - groupW) / 2;
        qreal pillY = L.titleH + 5 * s + extraY;
        L.sessionPill = QRectF(groupX, pillY, pillW, 32 * s);
        L.sessionInfoBtn = QRectF(groupX + pillW + pillGap, pillY,
                                  infoBtnW, 32 * s);
        L.rankingBtn = QRectF(L.sessionInfoBtn.right() + pillGap, pillY,
                              rankW, 32 * s);
        qreal segW = std::min(392 * s, w - 48 * s), segH = 36 * s;
        L.modeSeg = QRectF((w - segW) / 2, L.titleH + 44 * s + extraY, segW, segH);
        qreal segBtnW = (segW - 8 * s) / 3;
        L.modeSwBtn = QRectF(L.modeSeg.x() + 3 * s, L.modeSeg.y() + 3 * s,
                             segBtnW, segH - 6 * s);
        L.modeTimerBtn = QRectF(L.modeSwBtn.right() + 1 * s, L.modeSeg.y() + 3 * s,
                                segBtnW, segH - 6 * s);
        L.modePomoBtn = QRectF(L.modeTimerBtn.right() + 1 * s, L.modeSeg.y() + 3 * s,
                               segBtnW, segH - 6 * s);

        qreal ringD = std::max(std::min(w - 120 * s, 248 * s), 190 * s);
        qreal ringTop = L.titleH + 92 * s + extraY;
        L.ring = QRectF((w - ringD) / 2, ringTop, ringD, ringD);

        qreal btnsY = ringTop + ringD + 18 * s, bh = 44 * s;
        if (m_mode == MODE_POMODORO) {
            qreal mainW = 128 * s, sideW = 78 * s, gap = 8 * s;
            qreal x = (w - (sideW * 3 + mainW + gap * 3)) / 2;
            L.lapBtn = QRectF(x, btnsY, sideW, bh);
            L.mainBtn = QRectF(x + sideW + gap, btnsY, mainW, bh);
            L.restartBtn = QRectF(L.mainBtn.right() + gap, btnsY, sideW, bh);
            L.skipBtn = QRectF(L.restartBtn.right() + gap, btnsY, sideW, bh);
            L.resetBtn = QRectF();
        } else if (m_mode == MODE_STOPWATCH) {

            qreal markW = 78 * s, resetW = 78 * s, mainW = 132 * s,
                  restartW = 92 * s, gap = 8 * s;
            qreal totalW = markW + resetW + mainW + restartW + gap * 3;
            qreal x = (w - totalW) / 2;
            L.lapBtn = QRectF(x, btnsY, markW, bh);
            L.resetBtn = QRectF(L.lapBtn.right() + gap, btnsY, resetW, bh);
            L.mainBtn = QRectF(L.resetBtn.right() + gap, btnsY, mainW, bh);
            L.restartBtn = QRectF(L.mainBtn.right() + gap, btnsY, restartW, bh);
            L.skipBtn = QRectF();
        } else {
            qreal mainW = 142 * s, sideW = 98 * s, gap = 10 * s;
            qreal x = (w - (sideW * 2 + mainW + gap * 2)) / 2;
            L.lapBtn = QRectF(x, btnsY, sideW, bh);
            L.mainBtn = QRectF(x + sideW + gap, btnsY, mainW, bh);
            L.restartBtn = QRectF(x + sideW + gap + mainW + gap, btnsY, sideW, bh);
            L.skipBtn = QRectF();
            L.resetBtn = QRectF();
        }

        qreal linksY = btnsY + bh + 8 * s, linkH = 28 * s, linkGap = 8 * s;
        if (m_mode == MODE_STOPWATCH) {
            L.chipA = L.chipB = QRectF();
        } else {
            qreal linksTotal = (112 + 96) * s + linkGap;
            qreal lx = (w - linksTotal) / 2;
            L.chipA = QRectF(lx, linksY, 112 * s, linkH);
            L.chipB = QRectF(L.chipA.right() + linkGap, linksY, 96 * s, linkH);
        }

        qreal cardTop = m_mode == MODE_STOPWATCH ? btnsY + bh + 10 * s
                                                 : linksY + linkH + 10 * s;
        qreal cardBottom = h - 48 * s;
        qreal cardW = std::min(w - L.pad * 2, 612 * s);
        L.lapsCard = QRectF((w - cardW) / 2, cardTop, cardW,
                            std::max(cardBottom - cardTop, 60 * s));

        L.clearLapsBtn = QRectF(L.lapsCard.right() - 44 * s, cardTop + 10 * s,
                                28 * s, 28 * s);
        L.githubLink = QRectF(w - L.pad - 112 * s, h - 34 * s, 112 * s, 24 * s);

        qreal fieldW = 76 * s, fieldH = 54 * s, colonW = 18 * s;
        qreal fx = (w - (fieldW * 3 + colonW * 2)) / 2;
        qreal fy = L.lapsCard.y() + (L.lapsCard.height() - fieldH - 24 * s) / 2;
        for (int i = 0; i < 3; ++i)
            L.fieldRect[i] = QRectF(fx + i * (fieldW + colonW), fy, fieldW, fieldH);
        qreal pfx = (w - (fieldW * 2 + 28 * s)) / 2;
        for (int i = 0; i < 2; ++i)
            L.pomoFieldRect[i] = QRectF(pfx + i * (fieldW + 28 * s), fy - 14 * s,
                                        fieldW, fieldH);

        L.pomoInfoLink = QRectF((w - 30 * s) / 2,
                                L.pomoFieldRect[0].bottom() + 32 * s,
                                30 * s, 30 * s);
        L.pomoInfoCard = pomoInfoCardRect(s);
        {
            qreal hs = std::min(s, qreal(1.25));
            L.pomoInfoCloseBtn = QRectF(L.pomoInfoCard.right() - 52 * hs,
                                        L.pomoInfoCard.y() + 18 * hs,
                                        34 * hs, 30 * hs);
        }

        qreal hs = std::min(s, qreal(1.25));
        qreal helpW = std::min(880 * hs, w * 0.90);
        qreal helpH = std::min(680 * hs, h * 0.92);
        L.helpCard = QRectF((w - helpW) / 2, (h - helpH) / 2, helpW, helpH);
        L.helpCloseBtn = QRectF(L.helpCard.right() - 44 * s, L.helpCard.y() + 10 * s,
                                34 * s, 30 * s);

        {
            qreal cs = std::min(s, qreal(1.15));
            qreal noteH = soundNoteVisible() ? 30 * cs : 0;
            qreal cardW = std::min(392 * cs, w - 32 * cs);
            qreal cardH = std::min(428 * cs + noteH, h - 32 * cs);
            L.soundCard = QRectF((w - cardW) / 2, (h - cardH) / 2,
                                 cardW, cardH);
            L.soundCloseBtn = QRectF(L.soundCard.right() - 46 * cs,
                                     L.soundCard.y() + 10 * cs,
                                     34 * cs, 30 * cs);
            qreal rx = L.soundCard.x() + 16 * cs;
            qreal rw = cardW - 32 * cs;
            L.soundAlarmRow = QRectF(rx, L.soundCard.y() + 54 * cs,
                                     rw, 44 * cs);
            qreal ry = L.soundCard.y() + 110 * cs;
            for (int i = 0; i < 5; ++i) {
                qreal rh = (i == 4 ? 60 : 44) * cs;
                L.soundRow[i] = QRectF(rx, ry, rw, rh);
                L.soundPlay[i] = QRectF(rx + rw - 48 * cs,
                                        ry + (rh - 36 * cs) / 2,
                                        36 * cs, 36 * cs);
                ry += rh + 4 * cs;
            }
            L.soundNoteRect = QRectF(rx + 4 * cs, ry, rw - 8 * cs, noteH);
            L.soundChooseBtn = QRectF(rx, ry + noteH + 2 * cs, rw, 38 * cs);
        }
        return L;
    }

    int hitButton(const Layout& L, const QPointF& p) const {
        auto in = [&](const QRectF& r) { return r.contains(p); };
        if (m_mini) {
            if (in(L.miniPlayBtn)) return BTN_MINI_PLAY;
            if (in(L.miniExitBtn)) return BTN_MINI_EXIT;
            if (in(L.miniCloseBtn)) return BTN_MINI_CLOSE;
            return BTN_NONE;
        }
        if (m_sessUi != SESS_NONE) {

            if (in(L.closeBtn)) return BTN_CLOSE;
            if (in(L.maxBtn)) return BTN_MAX;
            if (in(L.minBtn)) return BTN_MIN;
            return BTN_NONE;
        }
        if (m_soundOpen) {
            if (in(L.soundCloseBtn)) return BTN_SOUND_CLOSE;
            if (in(L.soundAlarmRow)) return BTN_ALARM_TOGGLE;
            for (int i = 0; i < 5; ++i)
                if (in(L.soundPlay[i])) return BTN_SOUND_PLAY0 + i;
            for (int i = 0; i < 5; ++i)
                if (in(L.soundRow[i])) return BTN_SOUND_ROW0 + i;
            if (in(L.soundChooseBtn)) return BTN_SOUND_CHOOSE;
            return BTN_NONE;
        }
        if (m_helpOpen) {
            if (in(L.helpCloseBtn)) return BTN_HELP_CLOSE;
            if (in(L.helpBtn)) return BTN_HELP;
            return BTN_NONE;
        }
        if (m_pomoInfoOpen) {
            if (in(L.pomoInfoCloseBtn)) return BTN_POMO_INFO_CLOSE;
            return BTN_NONE;
        }
        if (m_langMenu) {

            for (int i = 0; i < 6; ++i)
                if (in(langOptionRect(L, scale(), i)))
                    return BTN_LANG_ROW0 + i;
            if (in(L.langBtn)) return BTN_LANG;
            return BTN_NONE;
        }
        if (in(L.helpBtn)) return BTN_HELP;
        if (in(L.langBtn)) return BTN_LANG;
        if (in(L.closeBtn)) return BTN_CLOSE;
        if (in(L.maxBtn)) return BTN_MAX;
        if (in(L.minBtn)) return BTN_MIN;
        if (in(L.miniBtn)) return BTN_MINI;
        if (in(L.themeBtn)) return BTN_THEME;
        if (in(L.sessionPill)) return BTN_SESSION_PILL;
        if (in(L.sessionInfoBtn)) return BTN_SESSION_INFO;
        if (in(L.rankingBtn)) return BTN_RANKING;
        if (in(L.modeSwBtn)) return BTN_MODE_SW;
        if (in(L.modeTimerBtn)) return BTN_MODE_TIMER;
        if (in(L.modePomoBtn)) return BTN_MODE_POMO;
        if (in(L.mainBtn)) return BTN_MAIN;
        if (m_mode == MODE_STOPWATCH && in(L.resetBtn)) return BTN_RESET;
        if (in(L.lapBtn)) return m_mode == MODE_STOPWATCH ? BTN_LAP : BTN_RESET;
        if (in(L.restartBtn)) return BTN_RESTART;
        if (m_mode == MODE_POMODORO) {
            if (in(L.skipBtn)) return BTN_SKIP;
            for (int i = 0; i < 2; ++i)
                if (in(L.pomoFieldRect[i])) return BTN_POMO_FIELD_FOCUS + i;
            if (in(L.chipA)) return BTN_ALARM_TOGGLE;
            if (in(L.chipB)) return BTN_SOUND;
            if (in(L.pomoInfoLink)) return BTN_POMO_INFO;
        } else if (m_mode == MODE_TIMER) {
            for (int i = 0; i < 3; ++i)
                if (in(L.fieldRect[i])) return BTN_FIELD_H + i;
            if (in(L.chipA)) return BTN_ALARM_TOGGLE;
            if (in(L.chipB)) return BTN_SOUND;
        } else {
            if (!m_laps.empty() && in(L.clearLapsBtn)) return BTN_CLEAR_LAPS;
        }
        if (in(L.githubLink)) return BTN_GITHUB;
        return BTN_NONE;
    }
    bool buttonEnabled(int id) const {
        switch (id) {
            case BTN_LAP: return elapsedMs() > 0;
            case BTN_RESET:
                if (m_mode == MODE_POMODORO)
                    return m_pomoRunning || m_pomoPhase != PHASE_FOCUS ||
                           m_pomoCycle != 1 ||
                           pomoRemainingMs() != pomoPhaseDurationMs();
                if (m_mode == MODE_TIMER)
                    return m_alarmRinging || m_timerFinished ||
                           timerRemainingMs() != m_timerDurationMs;

                return elapsedMs() >= 10;
            case BTN_SOUND_PLAY4:
                return customAvailable();
            case BTN_FIELD_H: case BTN_FIELD_M: case BTN_FIELD_S:
                return !m_timerRunning && !m_alarmRinging;
            case BTN_POMO_FIELD_FOCUS: case BTN_POMO_FIELD_BREAK:
                return !m_pomoRunning;
            case BTN_MAIN:
            case BTN_MINI_PLAY:
                return m_mode == MODE_TIMER
                           ? (m_alarmRinging || m_timerDurationMs > 0) : true;
            default: return true;
        }
    }

    QString T(const char* en, const char* pt) const {
        if (m_lang == 0) return QString::fromUtf8(en);
        if (m_lang == 1) return QString::fromUtf8(pt);
        static const QHash<QString, std::array<const char*, 4>> kTrans = {
        {"%1 starts", {"%1 inicios", "%1 démarrages", "%1 Starts", "%1 avvii"}},
        {"1 start", {"1 inicio", "1 démarrage", "1 Start", "1 avvio"}},
        {"A session with this name already exists.", {"Ya existe una sesión con este nombre.", "Une session avec ce nom existe déjà.", "Eine Sitzung mit diesem Namen gibt es schon.", "Esiste già una sessione con questo nome."}},
        {"Adjust the selected field", {"Ajustar el campo seleccionado", "Ajuster le champ sélectionné", "Ausgewähltes Feld anpassen", "Regola il campo selezionato"}},
        {"Adjust the times to your rhythm: 25/5 is a starting point, not a rule.", {"Ajusta los tiempos a tu ritmo: 25/5 es un punto de partida, no una regla.", "Adaptez les durées à votre rythme : 25/5 est un point de départ, pas une règle.", "Passe die Zeiten an deinen Rhythmus an: 25/5 ist ein Startpunkt, keine Regel.", "Adatta i tempi al tuo ritmo: 25/5 è un punto di partenza, non una regola."}},
        {"After 4 blocks, take a longer break (15 minutes).", {"Después de 4 bloques, toma un descanso más largo (15 minutos).", "Après 4 blocs, prenez une pause plus longue (15 minutes).", "Nach 4 Blöcken eine längere Pause machen (15 Minuten).", "Dopo 4 blocchi, fai una pausa più lunga (15 minuti)."}},
        {"Again", {"Otra vez", "Encore", "Nochmal", "Di nuovo"}},
        {"Alarm", {"Alarma", "Alarme", "Alarm", "Allarme"}},
        {"Alarm / Sound", {"Alarma / Sonido", "Alarme / Son", "Alarm / Ton", "Allarme / Suono"}},
        {"Alarm sound", {"Sonido de alarma", "Son de l'alarme", "Alarmton", "Suono allarme"}},
        {"Audio files (*.wav *.mp3 *.ogg *.m4a *.flac);;All files (*)", {"Archivos de audio (*.wav *.mp3 *.ogg *.m4a *.flac);;Todos los archivos (*)", "Fichiers audio (*.wav *.mp3 *.ogg *.m4a *.flac);;Tous les fichiers (*)", "Audiodateien (*.wav *.mp3 *.ogg *.m4a *.flac);;Alle Dateien (*)", "File audio (*.wav *.mp3 *.ogg *.m4a *.flac);;Tutti i file (*)"}},
        {"BREAK", {"DESCANSO", "PAUSE", "PAUSE", "PAUSA"}},
        {"COUNTING", {"CONTANDO", "EN COURS", "LÄUFT", "IN CORSO"}},
        {"Calm", {"Calma", "Calme", "Ruhig", "Calma"}},
        {"Cancel", {"Cancelar", "Annuler", "Abbrechen", "Annulla"}},
        {"Choose", {"Elegir", "Choisir", "Auswählen", "Scegli"}},
        {"Choose alarm sound", {"Elegir sonido de alarma", "Choisir le son de l'alarme", "Alarmton auswählen", "Scegli suono allarme"}},
        {"Choose file…", {"Elegir archivo…", "Choisir un fichier…", "Datei auswählen…", "Scegli file…"}},
        {"Classic", {"Clásico", "Classique", "Klassisch", "Classico"}},
        {"Copy the time", {"Copiar el tiempo", "Copier le temps", "Zeit kopieren", "Copia il tempo"}},
        {"Couldn't play that file — Classic will play.", {"No se pudo reproducir ese archivo: sonará Clásico.", "Impossible de lire ce fichier — Classique sera joué.", "Diese Datei konnte nicht abgespielt werden — Klassisch wird gespielt.", "Impossibile riprodurre quel file: suonerà Classico."}},
        {"Counts nothing at all", {"No cuenta nada", "Ne compte rien du tout", "Zählt gar nichts", "Non conta nulla"}},
        {"Create", {"Crear", "Créer", "Erstellen", "Crea"}},
        {"Current marker  ", {"Marcador actual  ", "Marqueur actuel  ", "Aktueller Marker  ", "Marcatore attuale  "}},
        {"Custom file not found — Classic will play.", {"Archivo personalizado no encontrado: sonará Clásico.", "Fichier personnalisé introuvable — Classique sera joué.", "Eigene Datei nicht gefunden — Klassisch wird gespielt.", "File personalizzato non trovato: suonerà Classico."}},
        {"Custom file not found — using Classic.", {"Archivo personalizado no encontrado: se usa Clásico.", "Fichier personnalisé introuvable — Classique utilisé.", "Eigene Datei nicht gefunden — Klassisch wird verwendet.", "File personalizzato non trovato: uso Classico."}},
        {"Custom sound", {"Sonido personalizado", "Son personnalisé", "Eigener Ton", "Suono personalizzato"}},
        {"Dawn", {"Amanecer", "Aube", "Morgenrot", "Alba"}},
        {"Delete", {"Supr", "Suppr", "Entf", "Canc"}},
        {"Delete session?", {"¿Eliminar sesión?", "Supprimer la session ?", "Sitzung löschen?", "Eliminare la sessione?"}},
        {"Delete session", {"Eliminar", "Supprimer", "Löschen", "Elimina"}},
        {"Double click", {"Doble clic", "Double-clic", "Doppelklick", "Doppio clic"}},
        {"During focus, no phone, no tabs, no quick checks. Note distractions on paper and return.", {"Durante el enfoque, sin teléfono, sin pestañas, sin vistazos rápidos. Anota las distracciones en papel y vuelve.", "Pendant la concentration, pas de téléphone, pas d'onglets, pas de vérifications rapides. Notez les distractions sur papier et revenez.", "Während der Fokuszeit kein Handy, keine Tabs, kein kurzes Nachsehen. Ablenkungen auf Papier notieren und zurück.", "Durante la concentrazione, niente telefono, niente schede, niente controlli rapidi. Annota le distrazioni su carta e torna."}},
        {"Each Start counts; time is kept", {"Cada inicio cuenta", "Chaque démarrage compte", "Jeder Start zählt", "Ogni avvio conta"}},
        {"Ends at ", {"Termina a las ", "Se termine à ", "Endet um ", "Termina alle "}},
        {"Ends at %02d:%02d", {"Termina a las %02d:%02d", "Se termine à %02d:%02d", "Endet um %02d:%02d", "Termina alle %02d:%02d"}},
        {"Exit fullscreen / close help", {"Salir / cerrar ayuda", "Quitter / fermer l'aide", "Verlassen / Hilfe schließen", "Esci / chiudi aiuto"}},
        {"Export", {"Exportar", "Exporter", "Exportieren", "Esporta"}},
        {"FOCUS", {"ENFOQUE", "CONCENTRATION", "FOKUS", "CONCENTRAZIONE"}},
        {"Free", {"Libre", "Libre", "Frei", "Libero"}},
        {"Exit mini mode", {"Salir del modo mini", "Quitter le mode mini", "Mini-Modus verlassen", "Esci dalla modalità mini"}},
        {"Fullscreen", {"Pantalla completa", "Plein écran", "Vollbild", "Schermo intero"}},
        {"Fullscreen (clock or bar)", {"Pantalla completa (reloj o barra)", "Plein écran (horloge ou barre)", "Vollbild (Uhr oder Leiste)", "Schermo intero (orologio o barra)"}},
        {"GENERAL", {"GENERAL", "GÉNÉRAL", "ALLGEMEIN", "GENERALE"}},
        {"Give the session a name.", {"Ponle un nombre a la sesión.", "Donnez un nom à la session.", "Gib der Sitzung einen Namen.", "Dai un nome alla sessione."}},
        {"HOW TO MAKE IT WORK", {"CÓMO HACERLO FUNCIONAR", "COMMENT ÇA MARCHE", "SO FUNKTIONIERT ES", "COME FARLO FUNZIONARE"}},
        {"Help", {"Ayuda", "Aide", "Hilfe", "Aiuto"}},
        {"If you finish early, review or plan the next block instead of stopping.", {"Si terminas antes, repasa o planifica el siguiente bloque en vez de parar.", "Si vous finissez tôt, révisez ou planifiez le bloc suivant au lieu de vous arrêter.", "Wenn du früher fertig bist, wiederhole oder plane den nächsten Block, statt aufzuhören.", "Se finisci prima, ripassa o pianifica il prossimo blocco invece di fermarti."}},
        {"In Free mode nothing is counted.", {"En modo Libre no se cuenta nada.", "En mode Libre, rien n'est compté.", "Im Frei-Modus wird nichts gezählt.", "In modalità Libero non viene contato nulla."}},
        {"Keyboard shortcuts and where things live", {"Atajos de teclado y dónde está cada cosa", "Raccourcis clavier et où se trouve chaque chose", "Tastenkürzel und wo alles ist", "Scorciatoie da tastiera e dove si trova tutto"}},
        {"LONG BREAK", {"DESCANSO LARGO", "PAUSE LONGUE", "LANGE PAUSE", "PAUSA LUNGA"}},
        {"Last 1 year", {"Último año", "Dernière année", "Letztes Jahr", "Ultimo anno"}},
        {"Last 3 months", {"Últimos 3 meses", "3 derniers mois", "Letzte 3 Monate", "Ultimi 3 mesi"}},
        {"Last 30 days", {"Últimos 30 días", "30 derniers jours", "Letzte 30 Tage", "Ultimi 30 giorni"}},
        {"Last 7 days", {"Últimos 7 días", "7 derniers jours", "Letzte 7 Tage", "Ultimi 7 giorni"}},
        {"Last year", {"Último año", "Dernière année", "Letztes Jahr", "Ultimo anno"}},
        {"Light / dark theme", {"Tema claro / oscuro", "Thème clair / sombre", "Helles / dunkles Design", "Tema chiaro / scuro"}},
        {"Longest total time first", {"Mayor tiempo total primero", "Temps total le plus long d'abord", "Längste Gesamtzeit zuerst", "Tempo totale più lungo prima"}},
        {"MARKERS", {"MARCADORES", "MARQUEURS", "MARKER", "MARCATORI"}},
        {"Mark", {"Marcar", "Marquer", "Markieren", "Segna"}},
        {"Mark a marker", {"Poner un marcador", "Placer un marqueur", "Marker setzen", "Metti un marcatore"}},
        {"Mini mode", {"Modo mini", "Mode mini", "Mini-Modus", "Modalità mini"}},
        {"Mini mode (always on top)", {"Modo mini (siempre visible)", "Mode mini (toujours au premier plan)", "Mini-Modus (immer im Vordergrund)", "Modalità mini (sempre in primo piano)"}},
        {"New session", {"Nueva sesión", "Nouvelle session", "Neue Sitzung", "Nuova sessione"}},
        {"No file chosen yet", {"Ningún archivo elegido", "Aucun fichier choisi", "Noch keine Datei gewählt", "Nessun file scelto"}},
        {"No markers recorded yet.", {"Aún no hay marcadores.", "Aucun marqueur pour le moment.", "Noch keine Marker.", "Nessun marcatore ancora."}},
        {"No sessions yet. Create a session to start ranking your study time.", {"Aún no hay sesiones. Crea una para empezar a clasificar tu tiempo de estudio.", "Aucune session pour le moment. Créez-en une pour classer votre temps d'étude.", "Noch keine Sitzungen. Erstelle eine, um deine Lernzeit zu ranken.", "Nessuna sessione ancora. Creane una per classificare il tuo tempo di studio."}},
        {"No sessions yet. Create one in the study session pill above the modes.", {"Aún no hay sesiones. Crea una en el botón de sesión sobre los modos.", "Aucune session. Créez-en une dans le bouton de session au-dessus des modes.", "Noch keine Sitzungen. Erstelle eine über die Sitzungs-Schaltfläche über den Modi.", "Nessuna sessione ancora. Creane una nel pulsante sessione sopra le modalità."}},
        {"On the break, actually rest: stand up, water, look away from the screen.", {"En el descanso, descansa de verdad: levántate, agua, mira lejos de la pantalla.", "Pendant la pause, reposez-vous vraiment : levez-vous, buvez de l'eau, regardez loin de l'écran.", "In der Pause wirklich erholen: aufstehen, Wasser, weg vom Bildschirm schauen.", "Nella pausa riposa davvero: alzati, bevi acqua, guarda lontano dallo schermo."}},
        {"PAUSED", {"PAUSADO", "EN PAUSE", "PAUSIERT", "IN PAUSA"}},
        {"Pause", {"Pausar", "Pause", "Pause", "Pausa"}},
        {"Pick a session above the modes", {"Elige una sesión sobre los modos", "Choisissez une session au-dessus des modes", "Sitzung über den Modi wählen", "Scegli una sessione sopra le modalità"}},
        {"Pick a wav, mp3, ogg, m4a or flac file.", {"Elige un archivo wav, mp3, ogg, m4a o flac.", "Choisissez un fichier wav, mp3, ogg, m4a ou flac.", "Wähle eine wav-, mp3-, ogg-, m4a- oder flac-Datei.", "Scegli un file wav, mp3, ogg, m4a o flac."}},
        {"Pick one task before starting; write it down.", {"Elige una tarea antes de empezar; anótala.", "Choisissez une tâche avant de commencer ; notez-la.", "Wähle eine Aufgabe vor dem Start; schreib sie auf.", "Scegli un compito prima di iniziare; scrivilo."}},
        {"Playful", {"Divertido", "Ludique", "Verspielt", "Divertente"}},
        {"READY", {"LISTO", "PRÊT", "BEREIT", "PRONTO"}},
        {"RUNNING", {"EN MARCHA", "EN COURS", "LÄUFT", "IN CORSO"}},
        {"Ranking (trophy)", {"Ranking (trofeo)", "Classement (trophée)", "Ranking (Pokal)", "Classifica (trofeo)"}},
        {"Rename session", {"Renombrar sesión", "Renommer la session", "Sitzung umbenennen", "Rinomina sessione"}},
        {"Reset", {"Poner a cero", "Réinitialiser", "Zurücksetzen", "Azzera"}},
        {"Reset the cycle", {"Reiniciar el ciclo", "Réinitialiser le cycle", "Zyklus zurücksetzen", "Azzera il ciclo"}},
        {"Restart", {"Reiniciar", "Redémarrer", "Neu starten", "Riavvia"}},
        {"Restart the countdown", {"Reiniciar la cuenta atrás", "Redémarrer le compte à rebours", "Countdown neu starten", "Riavvia il conto alla rovescia"}},
        {"Restart the phase", {"Reiniciar la fase", "Redémarrer la phase", "Phase neu starten", "Riavvia la fase"}},
        {"Resume", {"Continuar", "Reprendre", "Fortsetzen", "Riprendi"}},
        {"SESSIONS", {"SESIONES", "SESSIONS", "SITZUNGEN", "SESSIONI"}},
        {"STOPWATCH", {"CRONÓMETRO", "CHRONOMÈTRE", "STOPPUHR", "CRONOMETRO"}},
        {"Save", {"Guardar", "Enregistrer", "Speichern", "Salva"}},
        {"Session name, e.g. Mathematics", {"Nombre de la sesión, ej. Matemáticas", "Nom de la session, ex. Mathématiques", "Sitzungsname, z. B. Mathematik", "Nome sessione, es. Matematica"}},
        {"Session pill", {"Botón de sesión", "Bouton de session", "Sitzungs-Schaltfläche", "Pulsante sessione"}},
        {"Session ranking", {"Ranking de sesiones", "Classement des sessions", "Sitzungs-Ranking", "Classifica sessioni"}},
        {"Session time is not cleared when you reset the clock. The only way to clear it is by deleting the type.", {"El tiempo de la sesión no se borra al poner el reloj a cero. La única forma de borrarlo es eliminar el tipo.", "Le temps de session n'est pas effacé lorsque vous remettez l'horloge à zéro. La seule façon de l'effacer est de supprimer le type.", "Die Sitzungszeit wird nicht gelöscht, wenn du die Uhr zurücksetzt. Die einzige Möglichkeit, sie zu löschen, ist das Löschen des Typs.", "Il tempo della sessione non viene cancellato quando azzeri l'orologio. L'unico modo per cancellarlo è eliminare il tipo."}},
        {"Sessions organize your study time by subject, like Mathematics or Biology.", {"Las sesiones organizan tu tiempo de estudio por materia, como Matemáticas o Biología.", "Les sessions organisent votre temps d'étude par matière, comme les mathématiques ou la biologie.", "Sitzungen ordnen deine Lernzeit nach Fach, etwa Mathematik oder Biologie.", "Le sessioni organizzano il tempo di studio per materia, come Matematica o Biologia."}},
        {"Skip", {"Saltar", "Passer", "Überspringen", "Salta"}},
        {"Skip to the next phase", {"Saltar a la siguiente fase", "Passer à la phase suivante", "Zur nächsten Phase springen", "Salta alla fase successiva"}},
        {"Sound", {"Sonido", "Son", "Ton", "Suono"}},
        {"Space", {"Espacio", "Espace", "Leertaste", "Spazio"}},
        {"Space / Enter", {"Espacio / Enter", "Espace / Entrée", "Leertaste / Enter", "Spazio / Invio"}},
        {"Start", {"Iniciar", "Démarrer", "Start", "Avvia"}},
        {"Start / pause", {"Iniciar / pausar", "Démarrer / pause", "Start / Pause", "Avvia / pausa"}},
        {"Start / pause / stop the alarm", {"Iniciar / pausar / parar la alarma", "Démarrer / pause / arrêter l'alarme", "Start / Pause / Alarm stoppen", "Avvia / pausa / ferma l'allarme"}},
        {"Starts", {"Inicios", "Démarrages", "Starts", "Avvii"}},
        {"Stop alarm", {"Parar alarma", "Arrêter l'alarme", "Alarm stoppen", "Ferma allarme"}},
        {"Stopwatch", {"Cronómetro", "Chronomètre", "Stoppuhr", "Cronometro"}},
        {"Study session:", {"Sesión de estudio:", "Session d'étude :", "Lernsitzung:", "Sessione di studio:"}},
        {"Study session: ", {"Sesión de estudio: ", "Session d'étude : ", "Lernsitzung: ", "Sessione di studio: "}},
        {"Switch field", {"Cambiar de campo", "Changer de champ", "Feld wechseln", "Cambia campo"}},
        {"Switch sessions anytime in the pill above the modes.", {"Cambia de sesión cuando quieras en el botón sobre los modos.", "Changez de session à tout moment dans le bouton au-dessus des modes.", "Wechsle Sitzungen jederzeit über die Schaltfläche über den Modi.", "Cambia sessione quando vuoi nel pulsante sopra le modalità."}},
        {"TIME IS UP", {"TIEMPO AGOTADO", "TEMPS ÉCOULÉ", "ZEIT UM", "TEMPO SCADUTO"}},
        {"TIMER", {"TEMPORIZADOR", "MINUTEUR", "TIMER", "TIMER"}},
        {"That file could not be copied — using Classic.", {"Ese archivo no se pudo copiar: se usa Clásico.", "Ce fichier n'a pas pu être copié — Classique utilisé.", "Diese Datei konnte nicht kopiert werden — Klassisch wird verwendet.", "Quel file non è stato copiato: uso Classico."}},
        {"That file could not be played — using Classic.", {"Ese archivo no se pudo reproducir: se usa Clásico.", "Ce fichier n'a pas pu être lu — Classique utilisé.", "Diese Datei konnte nicht abgespielt werden — Klassisch wird verwendet.", "Quel file non è stato riprodotto: uso Classico."}},
        {"The trophy button next to the ? ranks sessions by total time, with today's time and starts (each Start / Resume press counts one).", {"El botón de trofeo junto al ? clasifica las sesiones por tiempo total, con el tiempo de hoy y los inicios (cada Iniciar / Continuar cuenta uno).", "Le bouton trophée à côté du ? classe les sessions par temps total, avec le temps du jour et les démarrages (chaque Démarrer / Reprendre compte).", "Die Pokal-Schaltfläche neben dem ? rankt Sitzungen nach Gesamtzeit, mit heutiger Zeit und Starts (jeder Start / Fortsetzen zählt).", "Il pulsante trofeo accanto al ? classifica le sessioni per tempo totale, con tempo di oggi e avvii (ogni Avvia / Riprendi conta uno)."}},
        {"The trophy button opens the ranking: total time, today's time and starts (how many times you pressed Start) for each session. Export there saves the sessions as CSV.", {"El botón de trofeo abre el ranking: tiempo total, tiempo de hoy e inicios de cada sesión. Exportar ahí guarda las sesiones en CSV.", "Le bouton trophée ouvre le classement : temps total, temps du jour et démarrages de chaque session. Exporter y enregistre les sessions en CSV.", "Die Pokal-Schaltfläche öffnet das Ranking: Gesamtzeit, heutige Zeit und Starts jeder Sitzung. Exportieren speichert dort die Sitzungen als CSV.", "Il pulsante trofeo apre la classifica: tempo totale, tempo di oggi e avvii di ogni sessione. Esporta lì salva le sessioni in CSV."}},
        {"Timer", {"Temporizador", "Minuteur", "Timer", "Timer"}},
        {"Toggle the alarm, pick its sound", {"Alarma y su sonido", "Alarme et son son", "Alarm und Ton wählen", "Allarme e suo suono"}},
        {"Total", {"Total", "Total", "Gesamt", "Totale"}},
        {"Total, today, starts, Export", {"Total, hoy, inicios, Exportar", "Total, aujourd'hui, démarrages, Exporter", "Gesamt, heute, Starts, Exportieren", "Totale, oggi, avvii, Esporta"}},
        {"Type focus / break minutes", {"Minutos de enfoque / descanso", "Minutes concentration / pause", "Fokus- / Pausenminuten", "Minuti concentrazione / pausa"}},
        {"Type the duration in the fields", {"Duración en los campos", "Durée dans les champs", "Dauer in die Felder", "Durata nei campi"}},
        {"What are sessions?", {"¿Qué son las sesiones?", "Que sont les sessions ?", "Was sind Sitzungen?", "Cosa sono le sessioni?"}},
        {"What is Pomodoro?", {"¿Qué es Pomodoro?", "Qu'est-ce que Pomodoro ?", "Was ist Pomodoro?", "Cos'è il Pomodoro?"}},
        {"With a session selected, all study time counts for it: stopwatch, timer and Pomodoro focus.", {"Con una sesión elegida, todo el tiempo de estudio cuenta para ella: cronómetro, temporizador y enfoque Pomodoro.", "Avec une session choisie, tout le temps d'étude compte pour elle : chronomètre, minuteur et concentration Pomodoro.", "Mit gewählter Sitzung zählt alle Lernzeit dafür: Stoppuhr, Timer und Pomodoro-Fokus.", "Con una sessione scelta, tutto il tempo di studio conta per lei: cronometro, timer e concentrazione Pomodoro."}},
        {"Work in focused blocks: 25 minutes of full focus, then a 5-minute break.", {"Trabaja en bloques de enfoque: 25 minutos de concentración total, luego 5 de descanso.", "Travaillez en blocs concentrés : 25 minutes de concentration totale, puis 5 minutes de pause.", "Arbeite in Fokusblöcken: 25 Minuten volle Konzentration, dann 5 Minuten Pause.", "Lavora in blocchi concentrati: 25 minuti di concentrazione totale, poi 5 minuti di pausa."}},
        {"break minutes", {"minutos de descanso", "minutes de pause", "Pausenminuten", "minuti di pausa"}},
        {"counts nothing", {"no cuenta nada", "ne compte rien", "zählt nichts", "non conta nulla"}},
        {"focus minutes", {"minutos de enfoque", "minutes de concentration", "Fokusminuten", "minuti di concentrazione"}},
        {"hours", {"horas", "heures", "Stunden", "ore"}},
        {"minutes", {"minutos", "minutes", "Minuten", "minuti"}},
        {"seconds", {"segundos", "secondes", "Sekunden", "secondi"}},
        {"today ", {"hoy ", "aujourd'hui ", "heute ", "oggi "}},
        {"“%1” and its recorded time will be removed.", {"«%1» y su tiempo registrado se eliminarán.", "« %1 » et son temps enregistré seront supprimés.", "„%1“ und die aufgezeichnete Zeit werden entfernt.", "«%1» e il suo tempo registrato verranno rimossi."}},
        {"“%s” and its recorded time will be removed.", {"«%s» y su tiempo registrado se eliminarán.", "« %s » et son temps enregistré seront supprimés.", "„%s“ und die aufgezeichnete Zeit werden entfernt.", "«%s» e il suo tempo registrato verranno rimossi."}},
        {"↑ ↓ / wheel", {"↑ ↓ / rueda", "↑ ↓ / molette", "↑ ↓ / Rad", "↑ ↓ / rotella"}},
        {"CSV file (*.csv);;All files (*)", {"Archivo CSV (*.csv);;Todos los archivos (*)", "Fichier CSV (*.csv);;Tous les fichiers (*)", "CSV-Datei (*.csv);;Alle Dateien (*)", "File CSV (*.csv);;Tutti i file (*)"}},
        };
        auto it = kTrans.constFind(QString::fromUtf8(en));
        if (it == kTrans.constEnd()) return QString::fromUtf8(en);
        return QString::fromUtf8(it.value()[size_t(m_lang - 2)]);
    }
    static const char* langCode(int lang) {
        static const char* codes[6] = {"EN", "PT", "ES",
                                       "FR", "DE", "IT"};
        return codes[std::clamp(lang, 0, 5)];
    }
    static const char* langPersistCode(int lang) {
        static const char* codes[6] = {"en", "pt", "es",
                                       "fr", "de", "it"};
        return codes[std::clamp(lang, 0, 5)];
    }
    static const char* langName(int lang) {
        static const char* names[6] = {
            "English", "Português", "Español",
            "Français", "Deutsch", "Italiano"};
        return names[std::clamp(lang, 0, 5)];
    }

    static int langFromPersistCode(const QString& v) {
        for (int i = 0; i < 6; ++i)
            if (v == QLatin1String(langPersistCode(i))) return i;
        return -1;
    }

    QRectF langMenuRect(const Layout& L, qreal s) const {
        qreal menuW = 172 * s;
        qreal x = std::clamp(L.langBtn.x(), 8 * s,
                             std::max(8 * s, width() - menuW - 8 * s));
        return QRectF(x, L.langBtn.bottom() + 6 * s, menuW,
                      (6 * 32 + 8) * s);
    }
    QRectF langOptionRect(const Layout& L, qreal s, int idx) const {
        QRectF menu = langMenuRect(L, s);
        return QRectF(menu.x() + 4 * s,
                      menu.y() + (4 + idx * 32) * s,
                      menu.width() - 8 * s, 32 * s);
    }

    static QFont font(qreal px, bool semibold) {
        QFont f(QStringLiteral("Poppins"));
        f.setPixelSize(int(px));
        f.setWeight(semibold ? QFont::DemiBold : QFont::Normal);
        return f;
    }

    static QFont fontMedium(qreal px) {
        QFont f(QStringLiteral("Poppins"));
        f.setPixelSize(int(px));
        f.setWeight(QFont::Medium);
        return f;
    }

    static QFont titleFont(qreal px) {
        QFont f(QStringLiteral("Chakra Petch"));
        f.setPixelSize(int(px));
        f.setWeight(QFont::DemiBold);
        f.setLetterSpacing(QFont::AbsoluteSpacing, px * 0.02);
        return f;
    }
    static void fillRound(QPainter& g, const QRectF& r, qreal radius,
                          const QColor& c) {
        g.setPen(Qt::NoPen);
        g.setBrush(c);
        g.drawRoundedRect(r, radius, radius);
    }
    static void strokeRound(QPainter& g, const QRectF& r, qreal radius,
                            const QColor& c, qreal width = 1.0) {
        g.setPen(QPen(c, width));
        g.setBrush(Qt::NoBrush);
        g.drawRoundedRect(r.adjusted(width / 2, width / 2, -width / 2, -width / 2),
                          radius, radius);
    }
    static void textIn(QPainter& g, const QString& t, const QFont& f,
                       const QColor& c, const QRectF& r,
                       Qt::Alignment horiz = Qt::AlignHCenter) {
        g.setFont(f);
        g.setPen(c);
        g.drawText(r, horiz | Qt::AlignVCenter, t);
    }
    static qreal textWidth(QPainter& g, const QString& t, const QFont& f) {
        return QFontMetricsF(f, g.device()).horizontalAdvance(t);
    }

    void drawWatermark(QPainter& g, const Palette& pal, qreal s,
                       qreal w, qreal h) {
        QSize sz{int(w), int(h)};
        qreal superSample = w <= 1280 ? std::max<qreal>(2.0, devicePixelRatioF())
                                      : devicePixelRatioF();
        if (m_bgCache.isNull() || m_bgSize != sz || m_bgDark != m_dark ||
            std::abs(m_bgScale - s) > 0.001 ||
            std::abs(m_bgSuperSample - superSample) > 0.001) {
            m_bgCache = QPixmap(int(std::ceil(w * superSample)),
                                int(std::ceil(h * superSample)));
            m_bgCache.setDevicePixelRatio(superSample);
            m_bgCache.fill(Qt::transparent);
            QPainter bg(&m_bgCache);
            bg.setRenderHint(QPainter::Antialiasing);
            bg.setRenderHint(QPainter::SmoothPixmapTransform);
            QColor ink = m_dark ? QColor(255, 255, 255, 18)
                                : QColor(0, 0, 0, 22);
            bg.setPen(QPen(ink, 1.5 * s, Qt::SolidLine, Qt::RoundCap,
                           Qt::RoundJoin));
            bg.setBrush(Qt::NoBrush);
            qreal step = 96 * s;
            int row = 0;
            for (qreal y = step * 0.55; y < h + step; y += step, ++row) {
                int col = 0;
                qreal x0 = (row % 2) ? step * 0.95 : step * 0.45;
                for (qreal x = x0; x < w + step; x += step, ++col) {
                    int kind = (col + row) % 3;
                    qreal rot = kind == 0 ? -14 : kind == 1 ? 7 : -5;
                    bg.save();
                    bg.translate(x, y);
                    bg.rotate(rot);
                    bg.scale(s * 0.72, s * 0.72);
                    if (kind == 0) {
                        bg.drawLine(QPointF(-4, -11), QPointF(4, -11));
                        bg.drawLine(QPointF(-4, -11), QPointF(-4, 6));
                        bg.drawLine(QPointF(4, -11), QPointF(4, 6));
                        bg.drawLine(QPointF(-4, 6), QPointF(0, 13));
                        bg.drawLine(QPointF(4, 6), QPointF(0, 13));
                        bg.drawLine(QPointF(-4, -6), QPointF(4, -6));
                    } else if (kind == 1) {
                        QPainterPath book;
                        book.moveTo(0, -8);
                        book.cubicTo(-5, -11, -10, -11, -14, -9);
                        book.lineTo(-14, 9);
                        book.cubicTo(-10, 7, -5, 7, 0, 10);
                        book.cubicTo(5, 7, 10, 7, 14, 9);
                        book.lineTo(14, -9);
                        book.cubicTo(10, -11, 5, -11, 0, -8);
                        bg.drawPath(book);
                        bg.drawLine(QPointF(0, -8), QPointF(0, 10));
                        bg.drawLine(QPointF(-10, -4), QPointF(-4, -4));
                        bg.drawLine(QPointF(-10, 1), QPointF(-4, 1));
                        bg.drawLine(QPointF(4, -4), QPointF(10, -4));
                        bg.drawLine(QPointF(4, 1), QPointF(10, 1));
                    } else {
                        bg.drawRoundedRect(QRectF(-9, -12, 18, 24), 2, 2);
                        bg.drawLine(QPointF(-4, -12), QPointF(-4, 12));
                        for (int i = 0; i < 4; ++i) {
                            qreal yy = -8 + i * 5.5;
                            bg.drawLine(QPointF(-9, yy), QPointF(-4, yy));
                        }
                        bg.drawLine(QPointF(0, -5), QPointF(6, -5));
                        bg.drawLine(QPointF(0, 0), QPointF(6, 0));
                        bg.drawLine(QPointF(0, 5), QPointF(4, 5));
                    }
                    bg.restore();
                }
            }
            m_bgSize = sz; m_bgDark = m_dark; m_bgScale = s;
            m_bgSuperSample = superSample;
        }

        QRectF clip = g.clipBoundingRect().intersected(QRectF(0, 0, w, h));
        if (!clip.isEmpty()) {
            qreal ss = m_bgSuperSample > 0 ? m_bgSuperSample : 1;
            g.drawPixmap(clip.topLeft(), m_bgCache,
                         QRectF(clip.x() * ss, clip.y() * ss,
                                clip.width() * ss, clip.height() * ss));
        }
        (void)pal;
    }

    static void drawBellIcon(QPainter& g, const QPointF& c, qreal s,
                             const QColor& fg) {
        g.save(); g.translate(c); g.scale(s, s);
        g.setPen(QPen(fg, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        QPainterPath bell;
        bell.moveTo(-5, 4);
        bell.cubicTo(-5, -1, -4, -6, 0, -6);
        bell.cubicTo(4, -6, 5, -1, 5, 4);
        bell.lineTo(-5, 4);
        g.drawPath(bell);
        g.drawArc(QRectF(-2, 4, 4, 4), 180 * 16, 180 * 16);
        g.restore();
    }
    static void drawSpeakerIcon(QPainter& g, const QPointF& c, qreal s,
                                const QColor& fg) {
        g.save(); g.translate(c); g.scale(s, s);
        g.setPen(QPen(fg, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        QPolygonF sp;
        sp << QPointF(-6, -2) << QPointF(-2.5, -2) << QPointF(2, -6)
           << QPointF(2, 6) << QPointF(-2.5, 2) << QPointF(-6, 2);
        g.drawPolygon(sp);
        g.drawArc(QRectF(1, -4.5, 7, 9), -55 * 16, 110 * 16);
        g.restore();
    }

    static void drawStateIcon(QPainter& g, const QPointF& c, qreal s,
                              bool on, const Palette& pal) {
        QColor fg = on ? pal.green : pal.red;
        g.setPen(QPen(fg, 1.5 * s, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawEllipse(c, 7 * s, 7 * s);
        if (on) {
            g.drawLine(c + QPointF(-3.2, 0.2) * s, c + QPointF(-1, 2.6) * s);
            g.drawLine(c + QPointF(-1, 2.6) * s, c + QPointF(3.4, -2.8) * s);
        } else {
            g.drawLine(c + QPointF(-2.6, -2.6) * s, c + QPointF(2.6, 2.6) * s);
            g.drawLine(c + QPointF(2.6, -2.6) * s, c + QPointF(-2.6, 2.6) * s);
        }
    }
    static void drawCopyIcon(QPainter& g, const QPointF& c, qreal s,
                             const QColor& fg) {
        g.save(); g.translate(c); g.scale(s, s);
        g.setPen(QPen(fg, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawRoundedRect(QRectF(-6, -3, 9, 9), 1.5, 1.5);
        g.drawLine(QPointF(-3, -3), QPointF(-3, -6));
        g.drawLine(QPointF(-3, -6), QPointF(6, -6));
        g.drawLine(QPointF(6, -6), QPointF(6, 3));
        g.drawLine(QPointF(6, 3), QPointF(3, 3));
        g.restore();
    }
    static void drawTrashIcon(QPainter& g, const QPointF& c, qreal s,
                              const QColor& fg) {
        g.save(); g.translate(c); g.scale(s, s);
        g.setPen(QPen(fg, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawLine(QPointF(-6, -4), QPointF(6, -4));
        g.drawLine(QPointF(-2.5, -4), QPointF(-2.5, -6.5));
        g.drawLine(QPointF(2.5, -4), QPointF(2.5, -6.5));
        g.drawLine(QPointF(-2.5, -6.5), QPointF(2.5, -6.5));
        QPainterPath bin;
        bin.moveTo(-4.5, -4);
        bin.lineTo(-3.5, 6.5);
        bin.lineTo(3.5, 6.5);
        bin.lineTo(4.5, -4);
        g.drawPath(bin);
        g.drawLine(QPointF(-1.6, -0.5), QPointF(-1.3, 3.8));
        g.drawLine(QPointF(1.6, -0.5), QPointF(1.3, 3.8));
        g.restore();
    }
    static void drawMiniIcon(QPainter& g, const QPointF& c, qreal s,
                             bool expand, const QColor& fg) {
        g.setPen(QPen(fg, 1.6 * s, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                QPointF corner = expand
                    ? c + QPointF(6.5 * sx, 6.5 * sy) * s
                    : c + QPointF(2 * sx, 2 * sy) * s;
                QPointF armX = expand
                    ? c + QPointF(2 * sx, 6.5 * sy) * s
                    : c + QPointF(6.5 * sx, 2 * sy) * s;
                QPointF armY = expand
                    ? c + QPointF(6.5 * sx, 2 * sy) * s
                    : c + QPointF(2 * sx, 6.5 * sy) * s;
                g.drawLine(armX, corner);
                g.drawLine(corner, armY);
            }
        }
    }
    static void drawChevronDown(QPainter& g, const QPointF& c, qreal s,
                                const QColor& fg) {
        g.setPen(QPen(fg, 1.6 * s, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawLine(c + QPointF(-4, -2) * s, c + QPointF(0, 2) * s);
        g.drawLine(c + QPointF(0, 2) * s, c + QPointF(4, -2) * s);
    }

    QRectF markerCopyRect(const Layout& L, qreal s, int i) const {
        qreal rowH = 38 * s;
        int display = int(m_laps.size()) - 1 - i;
        qreal y = L.lapsCard.y() + 48 * s + display * rowH - m_scrollPx;
        return QRectF(L.lapsCard.right() - 44 * s,
                      y + (rowH - 28 * s) / 2, 28 * s, 28 * s);
    }
    int markerCopyHit(const Layout& L, qreal s, const QPointF& p) const {
        if (m_mode != MODE_STOPWATCH || m_laps.empty()) return -1;
        qreal rowsTop = L.lapsCard.y() + 48 * s;
        if (p.y() < rowsTop || p.y() > L.lapsCard.bottom() - 6 * s)
            return -1;
        for (int i = 0; i < int(m_laps.size()); ++i)
            if (markerCopyRect(L, s, i).contains(p)) return i;
        return -1;
    }

    QRectF rankingExportMenuRect(qreal s) const {
        qreal cs = sessRankingScale(s);
        QRectF btn = sessRankingExportRect(sessRankingCard(s), s, cs);
        return QRectF(btn.x(), btn.bottom() + 6 * cs, btn.width(),
                      40 * cs);
    }
    QRectF rankingExportOptionRect(qreal s) const {
        qreal cs = sessRankingScale(s);
        return rankingExportMenuRect(s).adjusted(4 * cs, 4 * cs,
                                                  -4 * cs, -4 * cs);
    }
    void drawExportMenu(QPainter& g, const Palette& pal, qreal s) {
        if (!m_exportMenu || m_sessUi != SESS_RANKING) return;
        qreal cs = sessRankingScale(s);
        QRectF menu = rankingExportMenuRect(s);
        fillRound(g, menu.translated(0, 4 * cs), 10 * cs,
                  QColor(0, 0, 0, 90));
        fillRound(g, menu, 10 * cs, pal.surface);
        strokeRound(g, menu, 10 * cs, pal.border);
        QRectF opt = rankingExportOptionRect(s);
        bool hov = m_sessHoverKind == 15;
        if (hov) fillRound(g, opt, 7 * cs, pal.hoverBg);
        textIn(g, QStringLiteral("CSV"), font(13 * cs, true),
               hov ? pal.text : pal.secondary,
               QRectF(opt.x() + 12 * cs, opt.y(), opt.width() - 12 * cs,
                      opt.height()),
               Qt::AlignLeft);
    }
    void drawPeriodMenu(QPainter& g, const Palette& pal, qreal s) {
        if (!m_periodMenu || m_sessUi != SESS_RANKING) return;
        qreal cs = sessRankingScale(s);
        QRectF menu = rankingPeriodMenuRect(s);
        fillRound(g, menu.translated(0, 4 * cs), 10 * cs,
                  QColor(0, 0, 0, 90));
        fillRound(g, menu, 10 * cs, pal.surface);
        strokeRound(g, menu, 10 * cs, pal.border);
        for (int i = 0; i < 4; ++i) {
            QRectF opt = rankingPeriodOptionRect(s, i);
            bool hov = m_sessHoverKind == 17 && m_sessHoverIdx == i;
            bool cur = i == m_chartPeriod;
            if (hov) fillRound(g, opt, 7 * cs, pal.hoverBg);
            textIn(g, sessChartPeriodLabel(i), font(13 * cs, cur),
                   cur ? pal.green
                       : hov ? pal.text : pal.secondary,
                   QRectF(opt.x() + 12 * cs, opt.y(),
                          opt.width() - 12 * cs, opt.height()),
                   Qt::AlignLeft);
        }
    }
    void drawLangMenu(QPainter& g, const Palette& pal, qreal s,
                      const Layout& L) {
        if (!m_langMenu || m_sessUi != SESS_NONE || m_helpOpen ||
            m_soundOpen || m_pomoInfoOpen)
            return;
        QRectF menu = langMenuRect(L, s);
        fillRound(g, menu.translated(0, 4 * s), 10 * s,
                  QColor(0, 0, 0, 90));
        fillRound(g, menu, 10 * s, pal.surface);
        strokeRound(g, menu, 10 * s, pal.border);
        for (int i = 0; i < 6; ++i) {
            QRectF opt = langOptionRect(L, s, i);
            bool hov = m_hover == BTN_LANG_ROW0 + i;
            bool cur = i == m_lang;
            if (hov) fillRound(g, opt, 7 * s, pal.hoverBg);
            if (cur) {
                QPointF c(opt.x() + 15 * s, opt.center().y());
                g.setPen(QPen(pal.green, 1.8 * s, Qt::SolidLine,
                              Qt::RoundCap, Qt::RoundJoin));
                g.setBrush(Qt::NoBrush);
                g.drawLine(c + QPointF(-4.5, 0.5) * s,
                           c + QPointF(-1.2, 3.8) * s);
                g.drawLine(c + QPointF(-1.2, 3.8) * s,
                           c + QPointF(4.8, -3.8) * s);
            }
            textIn(g, QString::fromUtf8(langName(i)),
                   font(12.5 * s, cur),
                   cur ? pal.green
                       : hov ? pal.text : pal.secondary,
                   QRectF(opt.x() + 30 * s, opt.y(),
                          opt.width() - 30 * s, opt.height()),
                   Qt::AlignLeft);
            textIn(g, QString::fromLatin1(langCode(i)),
                   font(11 * s, false), pal.tertiary,
                   QRectF(opt.right() - 38 * s, opt.y(), 28 * s,
                          opt.height()),
                   Qt::AlignRight);
        }
    }
    void paintEvent(QPaintEvent* e) override {

        if (m_transFrom >= 0 && !m_transOld.isNull() &&
            !m_transNew.isNull() && m_transOld.size() == size() &&
            m_transNew.size() == size() && !m_helpOpen && !m_pomoInfoOpen &&
            !m_soundOpen && !m_langMenu && m_sessUi == SESS_NONE &&
            !m_mini) {
            QPainter g(this);
            g.setRenderHint(QPainter::Antialiasing);
            g.setRenderHint(QPainter::TextAntialiasing);
            qreal s = scale(), w = width();
            Palette pal = GetPalette(m_dark);
            Layout L = computeLayout();
            qreal e2 = transEase();
            qreal top = L.modeSeg.bottom() + 2;
            g.drawPixmap(0, 0, m_transOld);
            g.setOpacity(e2);
            g.drawPixmap(QPointF(0, top + (1 - e2) * 10 * s), m_transNew,
                         QRectF(0, top, w, height() - top));
            g.setOpacity(1);

            QRectF band(0, L.modeSeg.top() - 4 * s, w,
                        L.modeSeg.height() + 8 * s);
            g.save();
            g.setClipRect(band);
            g.fillRect(band, pal.bg);
            drawWatermark(g, pal, s, w, height());
            g.restore();
            QFont fBtn = font(14 * s, true);
            fillRound(g, L.modeSeg, L.modeSeg.height() / 2, pal.surface);
            strokeRound(g, L.modeSeg, L.modeSeg.height() / 2, pal.border);
            QRectF btns[3] = {L.modeSwBtn, L.modeTimerBtn, L.modePomoBtn};
            QRectF pill = btns[m_mode];
            if (m_transFrom != m_mode)
                pill.moveLeft(btns[m_transFrom].x() +
                              (btns[m_mode].x() - btns[m_transFrom].x()) * e2);
            fillRound(g, pill, pill.height() / 2, pal.primaryBg);
            auto segBtn = [&](const QRectF& r, const QString& label, bool sel) {
                textIn(g, label, fBtn,
                       (sel && e2 >= 0.5) ? pal.primaryText : pal.secondary, r);
            };
            segBtn(L.modeSwBtn, T("Stopwatch", "Cronômetro"),
                   m_mode == MODE_STOPWATCH);
            segBtn(L.modeTimerBtn, T("Timer", "Temporizador"),
                   m_mode == MODE_TIMER);
            segBtn(L.modePomoBtn, QStringLiteral("Pomodoro"),
                   m_mode == MODE_POMODORO);
            return;
        }
        QPainter g(this);
        g.setClipRect(e->rect());
        g.setRenderHint(QPainter::Antialiasing);
        g.setRenderHint(QPainter::TextAntialiasing);
        qreal s = scale(), w = width(), h = height();
        Palette pal = GetPalette(m_dark);
        Layout L = computeLayout();
        qint64 elapsed = elapsedMs(), timerLeft = timerRemainingMs();
        qint64 pomoLeft = pomoRemainingMs();
        qint64 displayMs = m_mode == MODE_TIMER ? timerLeft
                           : m_mode == MODE_POMODORO ? pomoLeft : elapsed;

        if (m_mini) {
            paintMini(g, e, L, pal);
            return;
        }
        g.fillRect(e->rect(), pal.bg);
        drawWatermark(g, pal, s, w, h);

        QFont fHeader = font(14 * s, true);
        QFont fSmall = font(11 * s, false);
        QFont fSmallSemi = font(11 * s, true), fBtn = font(14 * s, true);
        QFont fTime = font(46 * s, true), fCentis = font(22 * s, false);
        QFont fRow = font(13.5 * s, false), fRowSemi = font(13.5 * s, true);
        QFont fField = font(27 * s, true);

        {
            qreal tx = L.pad, ty = L.titleH / 2;
            qreal cx = tx + 8 * s, cy = ty + 1.5 * s, r = 7 * s;
            QPen pen(pal.text, 1.8 * s, Qt::SolidLine, Qt::RoundCap);
            g.setPen(pen);
            g.setBrush(Qt::NoBrush);
            g.drawEllipse(QPointF(cx, cy), r, r);
            g.drawLine(QPointF(cx, cy), QPointF(cx + 3.5 * s, cy - 3.5 * s));
            g.setPen(Qt::NoPen);
            g.setBrush(pal.text);
            g.drawEllipse(QPointF(cx, cy), 1.4 * s, 1.4 * s);
            fillRound(g, QRectF(cx - 3.5 * s, ty - 10.5 * s, 7 * s, 3 * s),
                      1.5 * s, pal.text);
            textIn(g, QStringLiteral("Study Timer"), fHeader, pal.text,
                   QRectF(tx + 24 * s, 0, 160 * s, L.titleH), Qt::AlignLeft);
        }

        if (m_hover == BTN_LANG || m_langMenu)
            fillRound(g, L.langBtn, 7 * s, pal.hoverBg);
        {
            QColor fg = (m_hover == BTN_LANG || m_langMenu)
                            ? pal.text : pal.secondary;
            textIn(g, QString::fromLatin1(langCode(m_lang)), fBtn, fg,
                   QRectF(L.langBtn.x(), L.langBtn.y(),
                          L.langBtn.width() - 18 * s, L.langBtn.height()));
            drawChevronDown(
                g, QPointF(L.langBtn.right() - 13 * s,
                           L.langBtn.center().y()), s, fg);
        }
        if (m_hover == BTN_HELP || m_helpOpen)
            fillRound(g, L.helpBtn, 7 * s, pal.hoverBg);
        textIn(g, T("Help", "Ajuda"), fBtn,
               (m_hover == BTN_HELP || m_helpOpen) ? pal.text : pal.secondary,
               L.helpBtn);

        {
            bool hov = m_hover == BTN_THEME;
            fillRound(g, L.themeBtn, L.themeBtn.height() / 2,
                      hov ? pal.hoverBg : pal.surface);
            strokeRound(g, L.themeBtn, L.themeBtn.height() / 2, pal.border);
            QPointF c = L.themeBtn.center();
            qreal r = 8 * s;
            if (m_dark) {
                QPen pen(pal.text, 1.6 * s, Qt::SolidLine, Qt::RoundCap);
                g.setPen(pen); g.setBrush(Qt::NoBrush);
                g.drawEllipse(c, r * 0.45, r * 0.45);
                for (int i = 0; i < 8; ++i) {
                    qreal a = i * M_PI / 4;
                    g.drawLine(c + QPointF(std::cos(a), std::sin(a)) * r * 0.72,
                               c + QPointF(std::cos(a), std::sin(a)) * r);
                }
            } else {
                g.setPen(Qt::NoPen); g.setBrush(pal.text);
                g.drawEllipse(c, r * 0.8, r * 0.8);
                g.setBrush(hov ? pal.hoverBg : pal.surface);
                g.drawEllipse(c + QPointF(r * 0.55, -r * 0.25), r * 0.75, r * 0.75);
            }
        }

        auto iconBtn = [&](const QRectF& r, int id) {
            if (m_hover == id)
                fillRound(g, r, 7 * s,
                          id == BTN_CLOSE ? QColor(232, 17, 35) : pal.hoverBg);
            QPointF c = r.center();
            QColor fg = (id == BTN_CLOSE && m_hover == id) ? QColor(255, 255, 255)
                                                           : pal.secondary;
            QPen pen(fg, 1.6 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            if (id == BTN_MIN) {
                g.setPen(pen);
                g.drawLine(c + QPointF(-6 * s, 0), c + QPointF(6 * s, 0));
            } else if (id == BTN_CLOSE) {
                g.setPen(pen);
                qreal a = 5.5 * s;
                g.drawLine(c + QPointF(-a, -a), c + QPointF(a, a));
                g.drawLine(c + QPointF(a, -a), c + QPointF(-a, a));
            } else {
                g.setPen(pen); g.setBrush(Qt::NoBrush);
                if (isFullScreen() || isMaximized() || m_demoMaximized) {
                    qreal q = 9 * s;
                    g.drawRect(QRectF(c + QPointF(-2.5 * s, -6.5 * s),
                                      QSizeF(q, q)));
                    g.setBrush(m_hover == id ? pal.hoverBg : pal.bg);
                    g.drawRect(QRectF(c + QPointF(-6.5 * s, -2.5 * s),
                                      QSizeF(q, q)));
                } else {
                    g.drawRect(QRectF(c + QPointF(-5.5 * s, -5.5 * s),
                                      QSizeF(11 * s, 11 * s)));
                }
            }
        };
        if (m_hover == BTN_MINI)
            fillRound(g, L.miniBtn, 7 * s, pal.hoverBg);
        drawMiniIcon(g, L.miniBtn.center(), s, false,
                     m_hover == BTN_MINI ? pal.text : pal.secondary);
        iconBtn(L.minBtn, BTN_MIN);
        iconBtn(L.maxBtn, BTN_MAX);
        iconBtn(L.closeBtn, BTN_CLOSE);

        drawSessionPill(g, L, pal, s);

        fillRound(g, L.modeSeg, L.modeSeg.height() / 2, pal.surface);
        strokeRound(g, L.modeSeg, L.modeSeg.height() / 2, pal.border);
        {
            QRectF btns[3] = {L.modeSwBtn, L.modeTimerBtn, L.modePomoBtn};
            QRectF pill = btns[m_mode];
            if (m_transFrom >= 0 && m_transFrom != m_mode)
                pill.moveLeft(btns[m_transFrom].x() +
                              (btns[m_mode].x() - btns[m_transFrom].x()) *
                                  transEase());
            fillRound(g, pill, pill.height() / 2, pal.primaryBg);
        }
        auto segBtn = [&](const QRectF& r, int id, const QString& label, bool sel) {
            if (!sel && m_hover == id)
                fillRound(g, r, r.height() / 2, pal.hoverBg);
            textIn(g, label, fBtn,
                   (sel && transEase() >= 0.5) ? pal.primaryText
                                               : pal.secondary, r);
        };
        segBtn(L.modeSwBtn, BTN_MODE_SW, T("Stopwatch", "Cronômetro"),
               m_mode == MODE_STOPWATCH);
        segBtn(L.modeTimerBtn, BTN_MODE_TIMER, T("Timer", "Temporizador"),
               m_mode == MODE_TIMER);
        segBtn(L.modePomoBtn, BTN_MODE_POMO, QStringLiteral("Pomodoro"),
               m_mode == MODE_POMODORO);

        {
            qreal penW = 6 * s;
            QRectF ring = L.ring.adjusted(penW, penW, -penW, -penW);

            g.setPen(Qt::NoPen);
            g.setBrush(pal.bg);
            g.drawEllipse(L.ring.adjusted(penW / 2, penW / 2,
                                          -penW / 2, -penW / 2));
            g.setPen(QPen(pal.track, penW));
            g.setBrush(Qt::NoBrush);
            g.drawEllipse(ring);
            qreal sweep;
            QColor arc = pal.text;
            if (m_mode == MODE_TIMER) {
                qreal frac = m_timerDurationMs > 0
                                 ? qreal(timerLeft) / qreal(m_timerDurationMs) : 0;
                sweep = frac * 360;
                if (m_alarmRinging || (m_timerRunning && timerLeft <= 10000))
                    arc = pal.red;
            } else if (m_mode == MODE_POMODORO) {
                qint64 dur = pomoPhaseDurationMs();
                sweep = dur > 0 ? qreal(pomoLeft) / qreal(dur) * 360 : 0;
                if (m_pomoRunning && pomoLeft <= 10000) arc = pal.red;
                else if (m_pomoPhase != PHASE_FOCUS) arc = pal.green;
            } else {
                sweep = qreal(elapsed % 60000) / 60000.0 * 360;
            }
            if (displayMs > 0 && sweep > 0.5) {
                g.setPen(QPen(arc, penW, Qt::SolidLine, Qt::RoundCap));
                g.drawArc(ring, 90 * 16, int(-sweep * 16));
            }
            g.setPen(Qt::NoPen);
            g.setBrush(pal.tertiary);
            QPointF c = L.ring.center();
            qreal rad = L.ring.width() / 2 - 16 * s;
            for (int i = 0; i < 4; ++i) {
                qreal a = i * M_PI / 2 - M_PI / 2;
                g.drawEllipse(c + QPointF(std::cos(a), std::sin(a)) * rad,
                              1.6 * s, 1.6 * s);
            }
        }

        {
            QPointF c = L.ring.center();
            QString status;
            QColor statusColor = pal.secondary;
            if (m_mode == MODE_POMODORO) {
                status = m_pomoPhase == PHASE_FOCUS ? T("FOCUS", "FOCO")
                         : m_pomoPhase == PHASE_BREAK ? T("BREAK", "PAUSA")
                         : T("LONG BREAK", "PAUSA LONGA");
                statusColor = !m_pomoRunning ? pal.secondary
                              : m_pomoPhase == PHASE_FOCUS ? pal.green : pal.text;
            } else if (m_mode == MODE_TIMER) {
                if (m_alarmRinging || m_timerFinished) {
                    status = T("TIME IS UP", "TEMPO ESGOTADO");
                    statusColor = pal.red;
                } else if (m_timerRunning) {
                    status = T("COUNTING", "CONTANDO");
                    statusColor = pal.green;
                } else if (timerLeft != m_timerDurationMs) status = T("PAUSED", "PAUSADO");
                else status = T("READY", "PRONTO");
            } else {
                status = m_running ? T("RUNNING", "EM ANDAMENTO")
                         : (elapsed > 0 ? T("PAUSED", "PAUSADO") : T("READY", "PRONTO"));
                if (m_running) statusColor = pal.green;
            }
            qreal stW = textWidth(g, status, fSmallSemi);
            qreal dotR = 3.5 * s, groupW = dotR * 2 + 7 * s + stW;
            qreal sx = c.x() - groupW / 2, sy = c.y() - 56 * s;
            g.setPen(Qt::NoPen); g.setBrush(statusColor);
            g.drawEllipse(QPointF(sx + dotR, sy), dotR, dotR);
            textIn(g, status, fSmallSemi, pal.secondary,
                   QRectF(sx + dotR * 2 + 7 * s, sy - 10 * s, stW + 4, 20 * s),
                   Qt::AlignLeft);

            QString main = FormatMain(displayMs), centis = FormatCentis(displayMs);

            QFont fT = fTime, fC = fCentis;
            qreal mainW = textWidth(g, main, fT);
            qreal centisW = textWidth(g, centis, fC);
            qreal maxW = L.ring.width() * 0.78, fit = 1;
            if (mainW + centisW > maxW) {
                fit = maxW / (mainW + centisW);
                fT = font(46 * s * fit, true);
                fC = font(22 * s * fit, false);
                mainW = textWidth(g, main, fT);
                centisW = textWidth(g, centis, fC);
            }
            qreal tx = c.x() - (mainW + centisW) / 2;
            qreal ty = c.y() - 30 * s * fit;
            textIn(g, main, fT, pal.text,
                   QRectF(tx, ty, mainW + 2, 60 * s * fit), Qt::AlignLeft);
            textIn(g, centis, fC, pal.tertiary,
                   QRectF(tx + mainW, ty + 22 * s * fit, centisW + 2,
                          34 * s * fit),
                   Qt::AlignLeft);

            QString sub;
            if (m_mode == MODE_POMODORO && m_pomoRunning) {
                QTime end = QTime::currentTime().addSecs(int(pomoLeft / 1000));
                sub = T("Ends at ", "Termina às ") + end.toString("HH:mm");
            } else if (m_mode == MODE_TIMER && m_timerRunning) {
                QTime end = QTime::currentTime().addSecs(int(timerLeft / 1000));
                sub = T("Ends at ", "Termina às ") + end.toString("HH:mm");
            } else if (m_mode == MODE_STOPWATCH && !m_laps.empty()) {
                sub = T("Current marker  ", "Marcador atual  ") +
                      FormatFull(elapsed - m_laps.back());
            }
            textIn(g, sub, fSmall, pal.secondary,
                   QRectF(c.x() - 150 * s, c.y() + 36 * s, 300 * s, 20 * s));
            if (m_mode == MODE_POMODORO) {

                int done = m_pomoPhase == PHASE_FOCUS ? m_pomoCycle - 1
                           : m_pomoCycle;
                qreal dotR = 4 * s, gap = 16 * s;
                qreal dx = c.x() - gap * 1.5;
                qreal dy = c.y() + 66 * s;
                for (int i = 0; i < 4; ++i) {
                    QPointF dc(dx + i * gap, dy);
                    if (i < done) {
                        g.setPen(Qt::NoPen); g.setBrush(pal.text);
                        g.drawEllipse(dc, dotR, dotR);
                    } else if (i == done && m_pomoPhase == PHASE_FOCUS) {
                        g.setPen(QPen(pal.text, 1.4 * s)); g.setBrush(Qt::NoBrush);
                        g.drawEllipse(dc, dotR, dotR);
                    } else {
                        g.setPen(Qt::NoPen); g.setBrush(pal.track);
                        g.drawEllipse(dc, dotR, dotR);
                    }
                }
            }
        }

        bool hoverPass = false;
        auto drawButton = [&](const QRectF& r, int id, const QString& label,
                              bool primary) {
            if ((m_hover == id) != hoverPass) return;
            bool enabled = buttonEnabled(id);
            bool hov = m_hover == id && enabled;
            qreal amt = (id >= 0 && id < 64) ? m_btnAmt[id] : 0;
            qreal k = 1 + 0.05 * amt, ss = s * k;
            QRectF rr(r.center().x() - r.width() * k / 2,
                      r.center().y() - r.height() * k / 2,
                      r.width() * k, r.height() * k);
            if (amt > 0.01)
                fillRound(g, rr.translated(0, 3 * s), 8 * ss,
                          QColor(0, 0, 0, int(70 * amt)));
            QColor fill, fg;
            if (primary && m_alarmRinging && m_mode == MODE_TIMER) {
                fill = pal.red; fg = QColor(255, 255, 255);
            } else if (primary) {
                fill = hov ? pal.primaryHover : pal.primaryBg;
                fg = pal.primaryText;
            } else {
                fill = hov ? pal.hoverBg : pal.surface;
                fg = pal.text;
            }
            if (!enabled) fg.setAlpha(110);
            fillRound(g, rr, 8 * ss, fill);
            if (!primary) strokeRound(g, rr, 8 * ss, pal.border);
            QFont fUse = amt != 0 ? font(14 * s * k, true) : fBtn;
            qreal iconSpace = id == BTN_MAIN ? 22 * ss : 0;
            qreal labelW = textWidth(g, label, fUse);

            qreal labelAvail = rr.width() - iconSpace - 12 * ss;
            if (labelW > labelAvail && labelW > 0) {
                fUse = font(std::max(9 * ss,
                                     14 * s * k * labelAvail / labelW),
                            true);
                labelW = textWidth(g, label, fUse);
            }
            qreal gx = rr.x() + (rr.width() - iconSpace - labelW) / 2;
            if (id == BTN_MAIN) {
                QPointF ic(gx + 7 * ss, rr.center().y());
                g.setPen(Qt::NoPen); g.setBrush(fg);
                bool running = m_mode == MODE_TIMER ? m_timerRunning
                               : m_mode == MODE_POMODORO ? m_pomoRunning : m_running;
                if (m_alarmRinging && m_mode == MODE_TIMER) {
                    g.drawRect(QRectF(ic.x() - 5.5 * ss, ic.y() - 5.5 * ss,
                                      11 * ss, 11 * ss));
                } else if (running) {
                    g.drawRect(QRectF(ic.x() - 5 * ss, ic.y() - 6 * ss, 3.6 * ss, 12 * ss));
                    g.drawRect(QRectF(ic.x() + 1.4 * ss, ic.y() - 6 * ss, 3.6 * ss, 12 * ss));
                } else {
                    QPolygonF tri;
                    tri << ic + QPointF(-4, -6.5) * ss << ic + QPointF(-4, 6.5) * ss
                        << ic + QPointF(7, 0) * ss;
                    g.drawPolygon(tri);
                }
            }
            textIn(g, label, fUse, fg,
                   QRectF(gx + iconSpace, rr.y(), labelW + 4, rr.height()),
                   Qt::AlignLeft);
        };
        for (int pass = 0; pass < 2; ++pass) {
        hoverPass = pass == 1;
        if (m_mode == MODE_POMODORO) {
            drawButton(L.lapBtn, BTN_RESET, T("Reset", "Zerar"), false);
            bool atStart = pomoLeft == pomoPhaseDurationMs();
            drawButton(L.mainBtn, BTN_MAIN,
                       m_pomoRunning ? T("Pause", "Pausar")
                                     : atStart ? T("Start", "Iniciar")
                                               : T("Resume", "Continuar"), true);
            drawButton(L.restartBtn, BTN_RESTART, T("Restart", "Reiniciar"), false);
            drawButton(L.skipBtn, BTN_SKIP, T("Skip", "Pular"), false);
        } else if (m_mode == MODE_TIMER) {
            drawButton(L.lapBtn, BTN_RESET, T("Reset", "Zerar"), false);
            QString mainLabel = m_alarmRinging ? T("Stop alarm", "Parar alarme")
                : m_timerRunning ? T("Pause", "Pausar")
                : (m_timerFinished || timerLeft != m_timerDurationMs)
                      ? T("Resume", "Continuar") : T("Start", "Iniciar");
            if (m_timerFinished && !m_alarmRinging) mainLabel = T("Again", "De novo");
            drawButton(L.mainBtn, BTN_MAIN, mainLabel, true);
            drawButton(L.restartBtn, BTN_RESTART, T("Restart", "Reiniciar"), false);
        } else {
            drawButton(L.lapBtn, BTN_LAP, T("Mark", "Marcar"), false);
            drawButton(L.resetBtn, BTN_RESET, T("Reset", "Zerar"), false);
            drawButton(L.mainBtn, BTN_MAIN,
                       m_running ? T("Pause", "Pausar")
                                 : (elapsed > 0 ? T("Resume", "Continuar")
                                                : T("Start", "Iniciar")), true);
            drawButton(L.restartBtn, BTN_RESTART, T("Restart", "Reiniciar"), false);
        }
        }

        auto drawLink = [&](const QRectF& r0, int id, const QString& label) {
            bool enabled = buttonEnabled(id);
            bool hov = m_hover == id && enabled;
            QRectF r = r0;
            if (m_pressed == id && enabled) r.translate(0, 1 * s);
            QColor fg = !enabled ? QColor(pal.tertiary.red(), pal.tertiary.green(),
                                          pal.tertiary.blue(), 90)
                                 : (hov ? pal.text : pal.secondary);
            fillRound(g, r, r.height() / 2, hov ? pal.hoverBg : pal.surface);
            QColor border = pal.border;
            if (!enabled) border.setAlpha(120);
            strokeRound(g, r, r.height() / 2, border);
            qreal lw = textWidth(g, label, fSmall);

            qreal stateW = id == BTN_ALARM_TOGGLE ? 22 * s : 0;
            qreal groupW = 15 * s + 6 * s + lw + stateW;
            qreal gx = r.x() + (r.width() - groupW) / 2;
            QPointF ic(gx + 7.5 * s, r.center().y());
            if (id == BTN_ALARM_TOGGLE) {
                drawBellIcon(g, ic, s, fg);
            } else if (id == BTN_SOUND) {
                drawSpeakerIcon(g, ic, s, fg);
            }
            textIn(g, label, fSmall, fg,
                   QRectF(gx + 21 * s, r.y(), lw + 4, r.height()),
                   Qt::AlignLeft);
            if (id == BTN_ALARM_TOGGLE)
                drawStateIcon(g, QPointF(gx + 21 * s + lw + 13 * s,
                                         r.center().y()),
                              s, m_alarmOn, pal);
        };
        if (m_mode == MODE_TIMER || m_mode == MODE_POMODORO) {
            drawLink(L.chipA, BTN_ALARM_TOGGLE, T("Alarm", "Alarme"));
            drawLink(L.chipB, BTN_SOUND, T("Sound", "Som"));
        }

        if (m_mode == MODE_POMODORO) {
            fillRound(g, L.lapsCard, 12 * s, pal.surface);
            strokeRound(g, L.lapsCard, 12 * s, pal.border);
            int values[2] = {m_pomoFocusMin, m_pomoBreakMin};
            const char* labelsEn[2] = {"focus minutes", "break minutes"};
            const char* labelsPt[2] = {"minutos de foco", "minutos de pausa"};
            bool editable = !m_pomoRunning;
            for (int i = 0; i < 2; ++i) {
                QRectF fr = L.pomoFieldRect[i];
                bool selected = editable && m_pomoSelectedField == i;
                fillRound(g, fr, 10 * s, selected ? pal.hoverBg : pal.bg);
                strokeRound(g, fr, 10 * s, selected ? pal.text : pal.border,
                            selected ? 1.6 : 1.0);
                QColor fg = pal.text;
                if (!editable) fg.setAlpha(120);
                textIn(g, QString::asprintf("%02d", values[i]), fField, fg, fr);
                textIn(g, T(labelsEn[i], labelsPt[i]), fSmall, pal.tertiary,
                       QRectF(fr.x() - 20 * s, fr.bottom() + 4 * s,
                              fr.width() + 40 * s, 18 * s));
            }
            {
                bool hov = m_hover == BTN_POMO_INFO;
                QRectF r = L.pomoInfoLink;
                fillRound(g, r, r.height() / 2,
                          hov ? pal.hoverBg : pal.surface);
                strokeRound(g, r, r.height() / 2, pal.border);
                textIn(g, QStringLiteral("?"), font(13.5 * s, true),
                       hov ? pal.text : pal.secondary, r);
            }
        } else if (m_mode == MODE_TIMER) {
            fillRound(g, L.lapsCard, 12 * s, pal.surface);
            bool flash = m_alarmRinging && m_flashPhase;
            strokeRound(g, L.lapsCard, 12 * s, flash ? pal.red : pal.border,
                        flash ? 2.0 : 1.0);
            qint64 parts[3] = {m_timerDurationMs / 3600000,
                               (m_timerDurationMs / 60000) % 60,
                               (m_timerDurationMs / 1000) % 60};
            const char* labelsEn[3] = {"hours", "minutes", "seconds"};
            const char* labelsPt[3] = {"horas", "minutos", "segundos"};
            bool editable = !m_timerRunning && !m_alarmRinging;
            for (int i = 0; i < 3; ++i) {
                QRectF fr = L.fieldRect[i];
                bool selected = editable && m_selectedField == i;
                fillRound(g, fr, 10 * s, selected ? pal.hoverBg : pal.bg);
                strokeRound(g, fr, 10 * s, selected ? pal.text : pal.border,
                            selected ? 1.6 : 1.0);
                QColor fg = pal.text;
                if (!editable) fg.setAlpha(120);
                textIn(g, QString::asprintf("%02lld", (long long)parts[i]),
                       fField, fg, fr);
                textIn(g, T(labelsEn[i], labelsPt[i]), fSmall, pal.tertiary,
                       QRectF(fr.x(), fr.bottom() + 4 * s, fr.width(), 18 * s));
                if (i < 2)
                    textIn(g, QStringLiteral(":"), fField, pal.tertiary,
                           QRectF(fr.right(), fr.y(), 18 * s, fr.height()));
            }
        } else {
            fillRound(g, L.lapsCard, 12 * s, pal.surface);
            strokeRound(g, L.lapsCard, 12 * s, pal.border);
            qreal headerH = 48 * s;
            QString markersTitle = T("MARKERS", "MARCADORES");
            qreal markersTitleW = textWidth(g, markersTitle, fSmallSemi);
            textIn(g, markersTitle, fSmallSemi, pal.secondary,
                   QRectF(L.lapsCard.x() + 16 * s, L.lapsCard.y(),
                          markersTitleW + 4, headerH),
                   Qt::AlignLeft);
            if (!m_laps.empty()) {
                QRectF pill(L.lapsCard.x() + 26 * s + markersTitleW,
                            L.lapsCard.y() + (headerH - 20 * s) / 2,
                            30 * s, 20 * s);
                fillRound(g, pill, 10 * s, pal.hoverBg);
                strokeRound(g, pill, 10 * s, pal.border);
                textIn(g, QString::number(m_laps.size()), fSmallSemi,
                       pal.secondary, pill);
                bool clearHov = m_hover == BTN_CLEAR_LAPS;
                if (clearHov) {
                    QColor bg = pal.red; bg.setAlpha(36);
                    fillRound(g, L.clearLapsBtn, 8 * s, bg);
                }
                QColor clearFg = pal.red;
                if (!clearHov) clearFg.setAlpha(165);
                drawTrashIcon(g, L.clearLapsBtn.center(), s, clearFg);
            }
            g.setPen(QPen(pal.border, 1));
            qreal rowsTop = L.lapsCard.y() + headerH;
            g.drawLine(QPointF(L.lapsCard.x() + 1, rowsTop),
                       QPointF(L.lapsCard.right() - 1, rowsTop));
            qreal rowsH = L.lapsCard.height() - headerH, rowH = 38 * s;
            if (m_laps.empty()) {
                textIn(g, T("No markers recorded yet.",
                       "Nenhum marcador registrado ainda."),
                       fRow, pal.tertiary,
                       QRectF(L.lapsCard.x(), rowsTop, L.lapsCard.width(), rowsH));
            } else {
                qreal contentH = rowH * qreal(m_laps.size());
                qreal maxScroll = std::max(0.0, contentH - rowsH);
                m_scrollPx = std::clamp(m_scrollPx, 0.0, maxScroll);
                g.save();
                g.setClipRect(QRectF(L.lapsCard.x() + 1, rowsTop,
                                     L.lapsCard.width() - 2, rowsH - 6 * s));
                for (int display = 0; display < int(m_laps.size()); ++display) {
                    int i = int(m_laps.size()) - 1 - display;
                    qreal y = rowsTop + display * rowH - m_scrollPx;
                    if (y + rowH < rowsTop || y > rowsTop + rowsH) continue;
                    qint64 lapMs = m_laps[i] - (i ? m_laps[i - 1] : 0);
                    textIn(g, QString::asprintf("#%02d", i + 1), fRow, pal.tertiary,
                           QRectF(L.lapsCard.x() + 16 * s, y, 52 * s, rowH),
                           Qt::AlignLeft);

                    textIn(g, FormatFull(lapMs), fRowSemi, pal.text,
                           QRectF(L.lapsCard.x() + 70 * s, y, 120 * s, rowH),
                           Qt::AlignLeft);

                    {
                        QString sess = markerSessionLabel(i);
                        if (!sess.isEmpty()) {
                            QFont fSess = font(13.5 * s, false);
                            fSess.setItalic(true);
                            qreal totalW =
                                textWidth(g, FormatFull(m_laps[i]), fRow);
                            qreal durW =
                                textWidth(g, FormatFull(lapMs), fRowSemi);
                            qreal barX = L.lapsCard.x() + 70 * s + durW +
                                         11 * s;
                            qreal sessX = barX + 12 * s;
                            qreal sessRight = L.lapsCard.right() -
                                              52 * s - totalW - 18 * s;
                            qreal sessW = sessRight - sessX;
                            if (sessW > 24 * s) {

                                QColor barCol = pal.tertiary;
                                barCol.setAlpha(150);
                                g.setPen(QPen(barCol, 1));
                                qreal barH = 15 * s;
                                qreal barY = y + (rowH - barH) / 2;
                                g.drawLine(QPointF(barX, barY),
                                           QPointF(barX, barY + barH));
                                QString shown =
                                    QFontMetricsF(fSess, g.device())
                                        .elidedText(sess, Qt::ElideRight,
                                                    sessW);
                                textIn(g, shown, fSess, pal.secondary,
                                       QRectF(sessX, y, sessW, rowH),
                                       Qt::AlignLeft);
                            }
                        }
                    }
                    textIn(g, FormatFull(m_laps[i]), fRow, pal.secondary,
                           QRectF(L.lapsCard.right() - 162 * s, y, 110 * s, rowH),
                           Qt::AlignRight);
                    {
                        QRectF copyBtn = markerCopyRect(L, s, i);
                        bool hov = m_copyHoverIdx == i;
                        bool copied = m_copiedIdx == i;
                        if (hov || copied)
                            fillRound(g, copyBtn, 8 * s, pal.hoverBg);
                        if (copied) {
                            QPointF c = copyBtn.center();
                            g.setPen(QPen(pal.green, 1.8 * s,
                                          Qt::SolidLine, Qt::RoundCap,
                                          Qt::RoundJoin));
                            g.setBrush(Qt::NoBrush);
                            g.drawLine(c + QPointF(-5, 0.5) * s,
                                       c + QPointF(-1.5, 4) * s);
                            g.drawLine(c + QPointF(-1.5, 4) * s,
                                       c + QPointF(5.5, -4) * s);
                        } else {
                            drawCopyIcon(g, copyBtn.center(), s,
                                         hov ? pal.text : pal.secondary);
                        }
                    }
                    if (display < int(m_laps.size()) - 1) {
                        g.setPen(QPen(pal.border, 1));
                        g.drawLine(QPointF(L.lapsCard.x() + 16 * s, y + rowH),
                                   QPointF(L.lapsCard.right() - 16 * s, y + rowH));
                    }
                }
                g.restore();
                if (maxScroll > 0) {
                    qreal trackH = rowsH - 12 * s;
                    qreal thumbH = std::max(28 * s, trackH * rowsH / contentH);
                    qreal thumbY = rowsTop + 6 * s +
                                   (trackH - thumbH) * (m_scrollPx / maxScroll);
                    fillRound(g, QRectF(L.lapsCard.right() - 7 * s, thumbY,
                                        3.5 * s, thumbH), 1.75 * s, pal.border);
                }
            }
        }

        {
            bool hov = m_hover == BTN_GITHUB;
            textIn(g, QStringLiteral("@Felpscripter"), fSmallSemi,
                   hov ? pal.text : pal.secondary, L.githubLink, Qt::AlignRight);
            if (hov) {
                qreal lw = textWidth(g, QStringLiteral("@Felpscripter"), fSmallSemi);
                g.setPen(QPen(pal.text, 1));
                qreal y = L.githubLink.center().y() + 9 * s;
                g.drawLine(QPointF(L.githubLink.right() - lw, y),
                           QPointF(L.githubLink.right(), y));
            }
        }

        if (m_helpOpen) paintHelp(g, L, pal, s, fRow, fRowSemi);
        if (m_pomoInfoOpen) paintPomoInfo(g, L, pal, s, fRow);
        if (m_sessUi != SESS_NONE)
            paintSessionUi(g, L, pal, s, fBtn, fSmall, fSmallSemi, fRow, fRowSemi);
        drawExportMenu(g, pal, s);
        drawPeriodMenu(g, pal, s);
        drawLangMenu(g, pal, s, L);
        if (m_soundOpen) paintSoundModal(g, L, pal, s, fSmall, fRow, fRowSemi);
        if (m_alarmRinging && m_flashPhase) {
            g.setPen(QPen(pal.red, 3));
            g.setBrush(Qt::NoBrush);
            g.drawRect(QRectF(1.5, 1.5, w - 3, h - 3));
        }
    }

    void paintMini(QPainter& g, QPaintEvent* e, const Layout& L,
                   const Palette& pal) {
        qreal w = width(), h = height();
        g.fillRect(e->rect(), pal.bg);
        qint64 displayMs = m_mode == MODE_TIMER ? timerRemainingMs()
                           : m_mode == MODE_POMODORO ? pomoRemainingMs()
                                                     : elapsedMs();
        bool running = m_mode == MODE_TIMER ? m_timerRunning
                       : m_mode == MODE_POMODORO ? m_pomoRunning : m_running;
        bool timeUp = m_mode == MODE_TIMER &&
                      (m_alarmRinging || m_timerFinished);

        QColor dot = timeUp ? pal.red
                     : running ? pal.green : pal.tertiary;
        g.setPen(Qt::NoPen);
        g.setBrush(dot);
        g.drawEllipse(QPointF(20, 22), 3.5, 3.5);
        QString line;
        QColor lineColor = pal.secondary;
        if (timeUp) {
            line = T("TIME IS UP", "TEMPO ESGOTADO");
            lineColor = pal.red;
        } else {
            line = activeSessionName();
            if (m_mode == MODE_POMODORO) {
                line += QStringLiteral(" \u00b7 ") +
                        (m_pomoPhase == PHASE_FOCUS ? T("FOCUS", "FOCO")
                         : m_pomoPhase == PHASE_BREAK ? T("BREAK", "PAUSA")
                         : T("LONG BREAK", "PAUSA LONGA"));
            }
        }
        QFont fLine = font(12, true);
        QString shown = QFontMetricsF(fLine, g.device()).elidedText(
            line, Qt::ElideRight, int(w - 118));
        textIn(g, shown, fLine, lineColor,
               QRectF(30, 8, w - 118, 28), Qt::AlignLeft);

        auto iconBtn = [&](const QRectF& r, int id) {
            if (m_hover == id)
                fillRound(g, r, 7,
                          id == BTN_MINI_CLOSE ? QColor(232, 17, 35)
                                               : pal.hoverBg);
            QColor fg = (id == BTN_MINI_CLOSE && m_hover == id)
                            ? QColor(255, 255, 255)
                            : m_hover == id ? pal.text : pal.secondary;
            if (id == BTN_MINI_EXIT) {
                drawMiniIcon(g, r.center(), 1, true, fg);
            } else {
                QPointF c = r.center();
                g.setPen(QPen(fg, 1.6, Qt::SolidLine, Qt::RoundCap));
                g.drawLine(c + QPointF(-5.5, -5.5), c + QPointF(5.5, 5.5));
                g.drawLine(c + QPointF(5.5, -5.5), c + QPointF(-5.5, 5.5));
            }
        };
        iconBtn(L.miniExitBtn, BTN_MINI_EXIT);
        iconBtn(L.miniCloseBtn, BTN_MINI_CLOSE);

        QString main = FormatMain(displayMs);
        QString centis = FormatCentis(displayMs);
        QFont fT = font(46, true), fC = font(22, false);
        qreal mainW = textWidth(g, main, fT);
        qreal centisW = textWidth(g, centis, fC);
        qreal maxW = w - 32, fit = 1;
        if (mainW + centisW > maxW) {
            fit = maxW / (mainW + centisW);
            fT = font(46 * fit, true);
            fC = font(22 * fit, false);
            mainW = textWidth(g, main, fT);
            centisW = textWidth(g, centis, fC);
        }
        qreal tx = (w - (mainW + centisW)) / 2;
        qreal ty = 42;
        textIn(g, main, fT, timeUp ? pal.red : pal.text,
               QRectF(tx, ty, mainW + 2, 62 * fit), Qt::AlignLeft);
        textIn(g, centis, fC, pal.tertiary,
               QRectF(tx + mainW, ty + 24 * fit, centisW + 2, 34 * fit),
               Qt::AlignLeft);

        QString label;
        if (m_mode == MODE_POMODORO) {
            label = m_pomoRunning ? T("Pause", "Pausar")
                    : pomoRemainingMs() == pomoPhaseDurationMs()
                        ? T("Start", "Iniciar") : T("Resume", "Continuar");
        } else if (m_mode == MODE_TIMER) {
            label = m_alarmRinging ? T("Stop alarm", "Parar alarme")
                    : m_timerRunning ? T("Pause", "Pausar")
                    : m_timerFinished ? T("Again", "De novo")
                    : timerRemainingMs() != m_timerDurationMs
                        ? T("Resume", "Continuar") : T("Start", "Iniciar");
        } else {
            label = m_running ? T("Pause", "Pausar")
                    : displayMs > 0 ? T("Resume", "Continuar")
                                    : T("Start", "Iniciar");
        }
        bool enabled = buttonEnabled(BTN_MINI_PLAY);
        bool hov = m_hover == BTN_MINI_PLAY && enabled;
        QRectF r = L.miniPlayBtn;
        if (m_pressed == BTN_MINI_PLAY && enabled) r.translate(0, 1);
        QColor fill = m_alarmRinging && m_mode == MODE_TIMER
                          ? pal.red
                          : hov ? pal.primaryHover : pal.primaryBg;
        QColor fg = m_alarmRinging && m_mode == MODE_TIMER
                        ? QColor(255, 255, 255) : pal.primaryText;
        if (!enabled) fg.setAlpha(110);
        fillRound(g, r, 10, fill);
        QFont fBtn = font(14, true);
        qreal labelW = textWidth(g, label, fBtn);
        qreal labelAvail = r.width() - 22 - 12;
        if (labelW > labelAvail && labelW > 0) {
            fBtn = font(std::max(qreal(9), 14 * labelAvail / labelW), true);
            labelW = textWidth(g, label, fBtn);
        }
        qreal gx = r.x() + (r.width() - 22 - labelW) / 2;
        QPointF ic(gx + 7, r.center().y());
        g.setPen(Qt::NoPen);
        g.setBrush(fg);
        if (m_alarmRinging && m_mode == MODE_TIMER) {
            g.drawRect(QRectF(ic.x() - 5.5, ic.y() - 5.5, 11, 11));
        } else if (running) {
            g.drawRect(QRectF(ic.x() - 5, ic.y() - 6, 3.6, 12));
            g.drawRect(QRectF(ic.x() + 1.4, ic.y() - 6, 3.6, 12));
        } else {
            QPolygonF tri;
            tri << ic + QPointF(-4, -6.5) << ic + QPointF(-4, 6.5)
                << ic + QPointF(7, 0);
            g.drawPolygon(tri);
        }
        textIn(g, label, fBtn, fg,
               QRectF(gx + 22, r.y(), labelW + 4, r.height()),
               Qt::AlignLeft);

        if (m_alarmRinging && m_flashPhase) {
            g.setPen(QPen(pal.red, 3));
            g.setBrush(Qt::NoBrush);
            g.drawRect(QRectF(1.5, 1.5, w - 3, h - 3));
        } else {
            strokeRound(g, QRectF(0, 0, w, h), 0, pal.border);
        }
    }

    void paintHelp(QPainter& g, const Layout& L, const Palette& pal, qreal s,
                   const QFont& fRow, const QFont& fRowSemi) {
        (void)fRow; (void)fRowSemi;
        g.fillRect(rect(), QColor(0, 0, 0, 165));
        fillRound(g, L.helpCard, 16 * s, pal.surface);
        strokeRound(g, L.helpCard, 16 * s, pal.border);
        qreal hs = std::min(s, qreal(1.25));
        qreal pad = 34 * hs;
        qreal hx = L.helpCard.x() + pad, hw = L.helpCard.width() - pad * 2;
        qreal y = L.helpCard.y() + 22 * hs;
        textIn(g, T("Help", "Ajuda"), titleFont(21 * hs), pal.text,
               QRectF(hx, y, 220 * hs, 34 * hs), Qt::AlignLeft);
        textIn(g, T("Keyboard shortcuts and where things live",
                    "Atalhos do teclado e onde fica cada coisa"),
               font(12.5 * hs, false), pal.secondary,
               QRectF(hx, y + 36 * hs, hw - 50 * hs, 22 * hs), Qt::AlignLeft);
        if (m_hover == BTN_HELP_CLOSE)
            fillRound(g, L.helpCloseBtn, 7 * s, pal.hoverBg);
        QPointF c = L.helpCloseBtn.center();
        g.setPen(QPen(pal.secondary, 1.6 * s, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(c + QPointF(-5, -5) * s, c + QPointF(5, 5) * s);
        g.drawLine(c + QPointF(5, -5) * s, c + QPointF(-5, 5) * s);
        qreal top = y + 74 * hs;
        g.setPen(QPen(pal.border, 1));
        g.drawLine(QPointF(hx, top - 12 * hs), QPointF(hx + hw, top - 12 * hs));
        struct Row { QString key, action; };
        struct Section { QString title; std::vector<Row> rows; };
        std::vector<Section> sections = {
            {T("STOPWATCH", "CRONÔMETRO"), {
                {T("Space", "Espaço"), T("Start / pause", "Iniciar / pausar")},
                {"L", T("Mark a marker", "Marcar marcador")},
                {"R", T("Restart", "Reiniciar")},
                {T("Delete", "Delete"), T("Reset", "Zerar")},
                {"Ctrl + C", T("Copy the time", "Copiar o tempo")},
            }},
            {T("TIMER", "TEMPORIZADOR"), {
                {T("Space / Enter", "Espaço / Enter"),
                 T("Start / pause / stop the alarm",
                   "Iniciar / pausar / parar o alarme")},
                {QString::fromUtf8("0–9"),
                 T("Type the duration in the fields",
                   "Digitar a duração nos campos")},
                {QString::fromUtf8("Tab / ← →"),
                 T("Switch field", "Trocar de campo")},
                {T("↑ ↓ / wheel", "↑ ↓ / roda"),
                 T("Adjust the selected field",
                   "Ajustar o campo selecionado")},
                {"R", T("Restart the countdown", "Reiniciar a contagem")},
                {T("Delete", "Delete"), T("Reset", "Zerar")},
                {T("Alarm / Sound", "Alarme / Som"),
                 T("Toggle the alarm, pick its sound",
                   "Ligar o alarme, escolher o som")},
            }},
            {QStringLiteral("POMODORO"), {
                {T("Space / Enter", "Espaço / Enter"),
                 T("Start / pause", "Iniciar / pausar")},
                {"N", T("Skip to the next phase", "Pular para a próxima fase")},
                {QString::fromUtf8("0–9"),
                 T("Type focus / break minutes",
                   "Digitar minutos de foco / pausa")},
                {"R", T("Restart the phase", "Reiniciar a fase")},
                {T("Delete", "Delete"), T("Reset the cycle", "Zerar o ciclo")},
            }},
            {T("SESSIONS", "SESSÕES"), {
                {T("Session pill", "Botão de sessão"),
                 T("Pick a session above the modes",
                   "Escolha a sessão acima dos modos")},
                {T("Free", "Livre"), T("Counts nothing at all", "Não conta nada")},
                {T("Ranking (trophy)", "Ranking (troféu)"),
                 T("Total, today, starts, Export",
                   "Total, hoje, inícios, Exportar")},
                {T("Starts", "Inícios"),
                 T("Each Start counts; time is kept",
                   "Cada início conta; o tempo fica")},
            }},
            {T("GENERAL", "GERAL"), {
                {"T", T("Light / dark theme", "Tema claro / escuro")},
                {"M", T("Mini mode (always on top)",
                          "Modo mini (sempre no topo)")},
                {"F11", T("Fullscreen", "Tela cheia")},
                {"Esc", T("Exit fullscreen / close help",
                          "Sair da tela cheia / fechar a ajuda")},
                {T("Double click", "Duplo clique"),
                 T("Fullscreen (clock or bar)",
                   "Tela cheia (relógio ou barra)")},
            }},
        };
        const qreal rowH = 30 * hs, headH = 36 * hs, secGap = 20 * hs;
        auto secH = [&](const Section& sec) {
            return headH + qreal(sec.rows.size()) * rowH;
        };
        bool twoCol = hw >= 640 * hs;
        qreal gap = 44 * hs;
        qreal colW = twoCol ? (hw - gap) / 2 : hw;
        qreal contentH;
        if (twoCol) {
            qreal left = secH(sections[0]) + secGap + secH(sections[1]);
            qreal right = secH(sections[2]) + secGap + secH(sections[3]) +
                          secGap + secH(sections[4]);
            contentH = std::max(left, right);
        } else {
            contentH = -secGap;
            for (const Section& sec : sections) contentH += secH(sec) + secGap;
        }
        qreal viewH = L.helpCard.bottom() - 22 * hs - top;
        qreal maxScroll = std::max(qreal(0), contentH - viewH);
        m_helpScroll = std::min(m_helpScroll, maxScroll);
        g.save();
        g.setClipRect(QRectF(L.helpCard.x() + 4 * hs, top - 6 * hs,
                             L.helpCard.width() - 8 * hs, viewH + 12 * hs));
        QFont fKey = font(12.5 * hs, true);
        QFont fAct = font(13 * hs, false);
        auto drawSection = [&](const Section& sec, qreal cx, qreal cy) {
            fillRound(g, QRectF(cx, cy + 3 * hs, 4 * hs, 16 * hs),
                      2 * hs, pal.green);
            textIn(g, sec.title, titleFont(13.5 * hs), pal.green,
                   QRectF(cx + 13 * hs, cy, colW - 13 * hs, 24 * hs),
                   Qt::AlignLeft);
            cy += headH;
            qreal keyColW = std::min(140 * hs, colW * 0.37);
            for (const Row& row : sec.rows) {
                qreal kw = std::min(keyColW - 10 * hs,
                    std::max(36 * hs,
                             textWidth(g, row.key, fKey) + 22 * hs));
                QRectF chip(cx, cy + 3 * hs, kw, 25 * hs);
                fillRound(g, chip, 6 * hs, pal.hoverBg);
                strokeRound(g, chip, 6 * hs, pal.border);
                textIn(g, row.key, fKey, pal.text, chip);
                QString action = QFontMetricsF(fAct, g.device()).elidedText(
                    row.action, Qt::ElideRight, int(colW - keyColW));
                textIn(g, action, fAct, pal.secondary,
                       QRectF(cx + keyColW, cy, colW - keyColW, rowH),
                       Qt::AlignLeft);
                cy += rowH;
            }
            return cy;
        };
        qreal startY = top - m_helpScroll;
        if (twoCol) {
            qreal ly = drawSection(sections[0], hx, startY);
            drawSection(sections[1], hx, ly + secGap);
            qreal rx = hx + colW + gap;
            qreal ry = drawSection(sections[2], rx, startY);
            ry = drawSection(sections[3], rx, ry + secGap);
            drawSection(sections[4], rx, ry + secGap);
            g.setPen(QPen(pal.border, 1));
            qreal midX = hx + colW + gap / 2;
            g.drawLine(QPointF(midX, startY + 2 * hs),
                       QPointF(midX, startY + contentH - 4 * hs));
        } else {
            qreal cy = startY;
            for (const Section& sec : sections)
                cy = drawSection(sec, hx, cy) + secGap;
        }
        g.restore();
        if (maxScroll > 0) {
            qreal trackH = viewH - 8 * hs;
            qreal thumbH = std::max(36 * hs, trackH * viewH / contentH);
            qreal thumbY = top + 4 * hs +
                           (trackH - thumbH) * (m_helpScroll / maxScroll);
            fillRound(g, QRectF(L.helpCard.right() - 12 * hs, thumbY,
                                4 * hs, thumbH),
                      2 * hs, pal.tertiary);
        }
    }

    void paintPomoInfo(QPainter& g, const Layout& L, const Palette& pal,
                       qreal s, const QFont& fRow) {
        (void)fRow;
        qreal hs = std::min(s, qreal(1.25));
        g.fillRect(rect(), QColor(0, 0, 0, 165));
        fillRound(g, L.pomoInfoCard, 16 * hs, pal.surface);
        strokeRound(g, L.pomoInfoCard, 16 * hs, pal.border);
        qreal pad = 34 * hs;
        qreal hx = L.pomoInfoCard.x() + pad;
        qreal hw = L.pomoInfoCard.width() - pad * 2;
        qreal y = L.pomoInfoCard.y() + 22 * hs;
        textIn(g, T("What is Pomodoro?", "O que é Pomodoro?"),
               titleFont(21 * hs), pal.text,
               QRectF(hx, y, hw - 50 * hs, 34 * hs), Qt::AlignLeft);
        if (m_hover == BTN_POMO_INFO_CLOSE)
            fillRound(g, L.pomoInfoCloseBtn, 7 * hs, pal.hoverBg);
        QPointF c = L.pomoInfoCloseBtn.center();
        g.setPen(QPen(pal.secondary, 1.6 * hs, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(c + QPointF(-5, -5) * hs, c + QPointF(5, 5) * hs);
        g.drawLine(c + QPointF(5, -5) * hs, c + QPointF(-5, 5) * hs);
        g.setPen(QPen(pal.border, 1));
        g.drawLine(QPointF(hx, L.pomoInfoCard.y() + 70 * hs),
                   QPointF(hx + hw, L.pomoInfoCard.y() + 70 * hs));
        qreal contentH = pomoInfoContentH(L.pomoInfoCard.width(), s);
        qreal maxScroll = std::max(qreal(0),
                                   contentH - L.pomoInfoCard.height());
        m_pomoInfoScroll = std::clamp(m_pomoInfoScroll, qreal(0), maxScroll);
        y = L.pomoInfoCard.y() + 86 * hs - m_pomoInfoScroll;
        g.save();
        g.setClipRect(QRectF(L.pomoInfoCard.x() + 4 * hs,
                             L.pomoInfoCard.y() + 78 * hs,
                             L.pomoInfoCard.width() - 8 * hs,
                             L.pomoInfoCard.height() - 90 * hs));
        QFont fBody = font(13.5 * hs, false);
        for (const auto& item : pomoInfoItems()) {
            if (item.first == 1) {
                y += 12 * hs;
                fillRound(g, QRectF(hx, y + 3 * hs, 4 * hs, 16 * hs),
                          2 * hs, pal.green);
                textIn(g, item.second, titleFont(13.5 * hs), pal.green,
                       QRectF(hx + 13 * hs, y, hw - 13 * hs, 24 * hs),
                       Qt::AlignLeft);
                y += 36 * hs;
                continue;
            }
            g.setPen(Qt::NoPen); g.setBrush(pal.green);
            g.drawEllipse(QPointF(hx + 3 * hs, y + 8 * hs), 2.2 * hs, 2.2 * hs);
            QRectF r(hx + 18 * hs, y, hw - 18 * hs, 10000 * hs);
            QRectF used = QFontMetricsF(fBody, g.device()).boundingRect(
                r, Qt::AlignLeft | Qt::TextWordWrap, item.second);
            g.setFont(fBody); g.setPen(pal.secondary);
            g.drawText(r, Qt::AlignLeft | Qt::TextWordWrap, item.second);
            y += used.height() + 14 * hs;
        }
        g.restore();
        drawInfoScrollbar(g, L.pomoInfoCard, s, pal, contentH,
                          m_pomoInfoScroll);
    }

    QString soundName(int id) const {
        switch (id) {
            case 1: return T("Dawn", "Amanhecer");
            case 2: return T("Playful", "Divertido");
            case 3: return T("Calm", "Calmo");
            case 4: return T("Custom sound", "Som personalizado");
            default: return T("Classic", "Clássico");
        }
    }
    bool customAvailable() const {
        if (m_alarmCustomFile.isEmpty()) return false;
        QFileInfo fi(stateDir() + "/" + m_alarmCustomFile);
        return fi.exists() && fi.size() > 0;
    }
    bool soundNoteVisible() const {
        return !m_soundNote.isEmpty() ||
               (m_alarmSound == 4 && !m_alarmCustomFile.isEmpty() &&
                !customAvailable());
    }
    QString soundNoteText() const {
        if (!m_soundNote.isEmpty()) return m_soundNote;
        return T("Custom file not found — using Classic.",
                 "Arquivo personalizado não encontrado — usando o Clássico.");
    }
    void paintSoundModal(QPainter& g, const Layout& L, const Palette& pal,
                         qreal s, const QFont& fSmall, const QFont& fRow,
                         const QFont& fRowSemi) {
        qreal cs = std::min(s, qreal(1.15));
        (void)fSmall; (void)fRow;
        g.fillRect(rect(), QColor(0, 0, 0, 165));
        fillRound(g, L.soundCard, 16 * cs, pal.surface);
        strokeRound(g, L.soundCard, 16 * cs, pal.border);
        qreal hx = L.soundCard.x() + 20 * cs;
        textIn(g, T("Sound", "Som"), titleFont(17 * cs), pal.text,
               QRectF(hx, L.soundCard.y() + 12 * cs, 200 * cs, 32 * cs),
               Qt::AlignLeft);
        if (m_hover == BTN_SOUND_CLOSE)
            fillRound(g, L.soundCloseBtn, 7 * cs, pal.hoverBg);
        {
            QPointF c = L.soundCloseBtn.center();
            g.setPen(QPen(pal.secondary, 1.6 * cs, Qt::SolidLine,
                          Qt::RoundCap));
            g.drawLine(c + QPointF(-5, -5) * cs, c + QPointF(5, 5) * cs);
            g.drawLine(c + QPointF(5, -5) * cs, c + QPointF(-5, 5) * cs);
        }

        {
            QRectF r = L.soundAlarmRow;
            if (m_hover == BTN_ALARM_TOGGLE)
                fillRound(g, r, 10 * cs, pal.hoverBg);
            drawBellIcon(g, QPointF(r.x() + 20 * cs, r.center().y()), cs,
                         pal.secondary);
            textIn(g, T("Alarm", "Alarme"), font(13.5 * cs, true), pal.text,
                   QRectF(r.x() + 40 * cs, r.y(), r.width() - 90 * cs,
                          r.height()),
                   Qt::AlignLeft);
            drawStateIcon(g, QPointF(r.right() - 24 * cs, r.center().y()),
                          cs, m_alarmOn, pal);
            g.setPen(QPen(pal.border, 1));
            g.drawLine(QPointF(r.x() + 4 * cs, r.bottom() + 6 * cs),
                       QPointF(r.right() - 4 * cs, r.bottom() + 6 * cs));
        }
        for (int i = 0; i < 5; ++i) {
            QRectF r = L.soundRow[i];
            bool selected = m_alarmSound == i;
            bool hov = m_hover == BTN_SOUND_ROW0 + i ||
                       m_hover == BTN_SOUND_PLAY0 + i;
            if (selected || hov) fillRound(g, r, 10 * cs, pal.hoverBg);
            if (selected) strokeRound(g, r, 10 * cs, pal.border);

            QPointF rc(r.x() + 20 * cs, r.center().y());
            if (selected) {
                drawStateIcon(g, rc, cs, true, pal);
            } else {
                g.setPen(QPen(pal.tertiary, 1.4 * cs));
                g.setBrush(Qt::NoBrush);
                g.drawEllipse(rc, 7 * cs, 7 * cs);
            }
            qreal tx = r.x() + 40 * cs;
            qreal tw = r.width() - 40 * cs - 56 * cs;
            if (i < 4) {
                textIn(g, soundName(i), fRowSemi, pal.text,
                       QRectF(tx, r.y(), tw, r.height()), Qt::AlignLeft);
            } else {
                textIn(g, soundName(i), fRowSemi, pal.text,
                       QRectF(tx, r.y() + 6 * cs, tw, 24 * cs),
                       Qt::AlignLeft);
                QString file = m_alarmCustomName.isEmpty()
                                   ? m_alarmCustomFile : m_alarmCustomName;
                if (file.isEmpty())
                    file = T("No file chosen yet", "Nenhum arquivo escolhido");
                QString elided = QFontMetricsF(font(11 * cs, false),
                                               g.device())
                                     .elidedText(file, Qt::ElideMiddle,
                                                 int(tw));
                textIn(g, elided, font(11 * cs, false), pal.tertiary,
                       QRectF(tx, r.y() + 30 * cs, tw, 22 * cs),
                       Qt::AlignLeft);
            }

            QRectF pr = L.soundPlay[i];
            bool playEnabled = buttonEnabled(BTN_SOUND_PLAY0 + i);
            bool playHov = m_hover == BTN_SOUND_PLAY0 + i && playEnabled;
            fillRound(g, pr, pr.height() / 2,
                      playHov ? pal.primaryBg : pal.surface);
            strokeRound(g, pr, pr.height() / 2, pal.border);
            QColor fg = !playEnabled ? QColor(pal.tertiary.red(),
                                              pal.tertiary.green(),
                                              pal.tertiary.blue(), 90)
                                     : (playHov ? pal.primaryText
                                                : pal.secondary);
            QPointF pc = pr.center();
            g.setPen(Qt::NoPen); g.setBrush(fg);
            QPolygonF tri;
            tri << pc + QPointF(-4, -6) * cs << pc + QPointF(-4, 6) * cs
                << pc + QPointF(7, 0) * cs;
            g.drawPolygon(tri);
        }
        if (soundNoteVisible()) {
            g.setFont(font(11 * cs, false));
            g.setPen(pal.red);
            g.drawText(L.soundNoteRect,
                       Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                       soundNoteText());
        }

        {
            QRectF r = L.soundChooseBtn;
            bool hov = m_hover == BTN_SOUND_CHOOSE;
            fillRound(g, r, r.height() / 2, hov ? pal.hoverBg : pal.surface);
            strokeRound(g, r, r.height() / 2, pal.border);
            QString label = T("Choose file…", "Escolher arquivo…");
            QFont f = font(12.5 * cs, true);
            qreal lw = textWidth(g, label, f);
            qreal gx = r.center().x() - (18 * cs + lw) / 2;
            QPointF ic(gx + 7 * cs, r.center().y());
            g.setPen(QPen(hov ? pal.text : pal.secondary, 1.5 * cs,
                          Qt::SolidLine, Qt::RoundCap));
            g.drawLine(ic + QPointF(-5 * cs, 0), ic + QPointF(5 * cs, 0));
            g.drawLine(ic + QPointF(0, -5 * cs), ic + QPointF(0, 5 * cs));
            textIn(g, label, f, hov ? pal.text : pal.secondary,
                   QRectF(gx + 18 * cs, r.y(), lw + 4, r.height()),
                   Qt::AlignLeft);
        }
    }

    static QString sessEncode(const QString& name) {
        QByteArray utf8 = name.toUtf8();
        QString out;
        for (char c : utf8) {
            bool safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                        (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
            if (safe) out += QChar(c);
            else out += QString::asprintf("%%%02X", (unsigned char)c);
        }
        return out;
    }
    static QString sessDecode(const QString& enc) {
        QByteArray bytes;
        for (int i = 0; i < enc.size(); ++i) {
            if (enc[i] == '%' && i + 2 < enc.size()) {
                bytes.append(char(enc.mid(i + 1, 2).toInt(nullptr, 16)));
                i += 2;
            } else bytes.append(enc[i].toLatin1());
        }
        return QString::fromUtf8(bytes);
    }
    static QString sessTodayKey() {
        return QDate::currentDate().toString(Qt::ISODate);
    }
    static qint64 sessTodayMs(const Session& se) {
        return se.days.value(sessTodayKey(), 0);
    }

    static QString sessFormatMs(qint64 ms) {
        if (ms < 0) ms = 0;
        return QString::asprintf("%lldh %02lldm %02llds",
                                 (long long)(ms / 3600000),
                                 (long long)((ms / 60000) % 60),
                                 (long long)((ms / 1000) % 60));
    }

    static bool sessParseLine(const QString& val, Session& se) {
        QStringList parts = val.split('|');
        if (parts.size() < 2) return false;
        se = Session();
        se.name = sessDecode(parts[0]);
        se.totalMs = parts[1].toLongLong();
        QString daysPart;
        if (parts.size() >= 4) {
            se.starts = parts[2].toLongLong();
            daysPart = parts.mid(3).join(QStringLiteral("|"));
        } else if (parts.size() == 3) {
            if (parts[2].contains(':') || parts[2].isEmpty())
                daysPart = parts[2];
            else
                se.starts = parts[2].toLongLong();
        }
        if (!daysPart.isEmpty())
            for (const QString& d : daysPart.split(',')) {
                int colon = d.indexOf(':');
                if (colon > 0)
                    se.days[d.left(colon)] = d.mid(colon + 1).toLongLong();
            }
        return !se.name.isEmpty();
    }

    qint64 sessLiveExtraMs(int idx) const {
        if (idx < 0 || idx != m_activeSession || !m_sessCounting ||
            m_sessLastMs <= 0)
            return 0;
        return std::max<qint64>(0, EpochMs() - m_sessLastMs);
    }
    qint64 sessDisplayTotalMs(int idx) const {
        return m_sessions[idx].totalMs + sessLiveExtraMs(idx);
    }
    qint64 sessDisplayTodayMs(int idx) const {
        return sessTodayMs(m_sessions[idx]) + sessLiveExtraMs(idx);
    }

    void sessNoteUserStart() {
        if (m_activeSession >= 0 &&
            m_activeSession < int(m_sessions.size()))
            m_sessions[m_activeSession].starts += 1;
    }
    bool sessIsCounting() const {
        return m_running || m_timerRunning ||
               (m_pomoRunning && m_pomoPhase == PHASE_FOCUS);
    }
    void sessCreditInterval(qint64 startMs, qint64 endMs, int idx) {
        if (idx < 0 || idx >= int(m_sessions.size()) || endMs <= startMs)
            return;
        Session& se = m_sessions[idx];
        qint64 cur = startMs;
        while (cur < endMs) {
            QDateTime dt = QDateTime::fromMSecsSinceEpoch(cur);
            qint64 nextMid = QDateTime(dt.date().addDays(1), QTime(0, 0))
                                 .toMSecsSinceEpoch();
            qint64 segEnd = std::min(endMs, nextMid);
            qint64 add = segEnd - cur;
            se.totalMs += add;
            se.days[dt.date().toString(Qt::ISODate)] += add;
            cur = segEnd;
        }

    }

    void sessSync() {
        qint64 now = EpochMs();
        if (m_sessLastMs > 0 && m_sessCounting && m_activeSession >= 0)
            sessCreditInterval(m_sessLastMs, now, m_activeSession);
        m_sessLastMs = now;
        m_sessCounting = sessIsCounting();
    }
    void selectSession(int idx) {
        sessSync();
        m_activeSession = idx;
        m_sessLastMs = EpochMs();
        m_sessCounting = sessIsCounting();
        saveState();
        update();
    }
    int sessFind(const QString& name) const {
        for (int i = 0; i < int(m_sessions.size()); ++i)
            if (m_sessions[i].name.compare(name, Qt::CaseInsensitive) == 0)
                return i;
        return -1;
    }
    QString activeSessionName() const {
        return m_activeSession >= 0 ? m_sessions[m_activeSession].name
                                    : T("Free", "Livre");
    }

    QString markerSessionLabel(int i) const {
        if (i < 0 || i >= int(m_lapSessions.size())) return QString();
        const QString& v = m_lapSessions[size_t(i)];
        if (v == QStringLiteral("*")) return T("Free", "Livre");
        return v;
    }

    int sessListCount() const { return int(m_sessions.size()) + 1; }
    QRectF sessPanelRect(const Layout& L, qreal s) const {
        int rows = std::min(sessListCount() + 1, 7);
        qreal pw = std::min(400 * s, width() - 32 * s);
        qreal ph = rows * 44 * s + 16 * s;
        qreal y = L.sessionPill.bottom() + 6 * s;
        if (y + ph > height() - 12 * s) y = height() - 12 * s - ph;
        return QRectF((width() - pw) / 2, y, pw, ph);
    }
    QRectF sessRowRect(const QRectF& panel, int row, qreal s) const {

        return QRectF(panel.x() + 8 * s,
                      panel.y() + 8 * s + (row - m_sessScroll) * 44 * s,
                      panel.width() - 16 * s, 40 * s);
    }
    QRectF sessCardRect(qreal wMax, qreal hgt, qreal s) const {
        qreal cw = std::min(wMax * s, width() - 40 * s);
        qreal ch = std::min(hgt * s, height() - 40 * s);
        return QRectF((width() - cw) / 2, (height() - ch) / 2, cw, ch);
    }

    std::vector<QString> sessInfoBullets() const {
        return {
            T("Sessions organize your study time by subject, like "
              "Mathematics or Biology.",
              "As sessões organizam seu tempo de estudo por matéria, "
              "como Matemática ou Biologia."),
            T("With a session selected, all study time counts for it: "
              "stopwatch, timer and Pomodoro focus.",
              "Com uma sessão selecionada, todo o tempo de estudo "
              "conta para ela: cronômetro, temporizador e foco do "
              "Pomodoro."),
            T("In Free mode nothing is counted.",
              "No modo Livre nada é contabilizado."),
            T("Switch sessions anytime in the pill above the modes.",
              "Troque de sessão quando quiser no botão acima dos "
              "modos."),
            T("The trophy button opens the ranking: total time, "
              "today's time and starts (how many times you pressed "
              "Start) for each session. Export there saves the "
              "sessions as CSV.",
              "O botão de troféu abre o ranking: tempo total, "
              "tempo de hoje e inícios (quantas vezes você "
              "pressionou Iniciar) de cada sessão. Exportar lá "
              "salva as sessões em CSV."),
            T("Session time is not cleared when you reset the "
              "clock. The only way to clear it is by deleting "
              "the type.",
              "O tempo da sessão não é apagado ao zerar o "
              "relógio. A única forma de zerar é excluindo o "
              "tipo.")};
    }
    std::vector<std::pair<int, QString>> pomoInfoItems() const {
        return {
            {0, T("Work in focused blocks: 25 minutes of full focus, then a "
                  "5-minute break.",
                  "Trabalhe em blocos de foco: 25 minutos de concentração "
                  "total, depois 5 minutos de pausa.")},
            {0, T("After 4 blocks, take a longer break (15 minutes).",
                  "Depois de 4 blocos, faça uma pausa maior (15 minutos).")},
            {1, T("HOW TO MAKE IT WORK", "COMO FAZER FUNCIONAR")},
            {0, T("Pick one task before starting; write it down.",
                  "Escolha uma tarefa antes de começar; anote ela.")},
            {0, T("During focus, no phone, no tabs, no quick checks. Note "
                  "distractions on paper and return.",
                  "No foco, sem celular, sem abas, sem \"só uma olhadinha\". "
                  "Anote a distração no papel e volte.")},
            {0, T("On the break, actually rest: stand up, water, look away "
                  "from the screen.",
                  "Na pausa, descanse de verdade: levante, beba água, olhe "
                  "pra longe da tela.")},
            {0, T("If you finish early, review or plan the next block instead "
                  "of stopping.",
                  "Se terminar antes, revise ou planeje o próximo bloco em "
                  "vez de parar.")},
            {0, T("Adjust the times to your rhythm: 25/5 is a starting point, "
                  "not a rule.",
                  "Ajuste os tempos ao seu ritmo: 25/5 é ponto de partida, "
                  "não regra.")}};
    }
    qreal wrappedH(const QString& text, qreal textW, qreal s) const {
        qreal hs = std::min(s, qreal(1.25));
        QRectF r(0, 0, textW, 10000 * hs);
        return QFontMetricsF(font(13.5 * hs, false)).boundingRect(
                   r, Qt::AlignLeft | Qt::TextWordWrap, text).height();
    }
    qreal sessInfoContentH(qreal cardW, qreal s) const {
        qreal hs = std::min(s, qreal(1.25));
        qreal h = 86 * hs + 28 * hs;
        for (const QString& b : sessInfoBullets())
            h += wrappedH(b, cardW - 86 * hs, s) + 14 * hs;
        return h - 14 * hs;
    }
    QRectF sessInfoCardRect(qreal s) const {
        qreal hs = std::min(s, qreal(1.25));
        qreal cw = std::min({760 * hs, width() * 0.90, width() - 32 * hs});
        qreal ch = std::min(sessInfoContentH(cw, s), height() * 0.90);
        return QRectF((width() - cw) / 2, (height() - ch) / 2, cw, ch);
    }
    qreal pomoInfoContentH(qreal cardW, qreal s) const {
        qreal hs = std::min(s, qreal(1.25));
        qreal h = 86 * hs + 28 * hs;
        for (const auto& item : pomoInfoItems()) {
            if (item.first == 1) h += 12 * hs + 36 * hs;
            else h += wrappedH(item.second, cardW - 86 * hs, s) + 14 * hs;
        }
        return h - 14 * hs;
    }
    QRectF pomoInfoCardRect(qreal s) const {
        qreal hs = std::min(s, qreal(1.25));
        qreal cw = std::min({760 * hs, width() * 0.90, width() - 32 * hs});
        qreal ch = std::min(pomoInfoContentH(cw, s), height() * 0.90);
        return QRectF((width() - cw) / 2, (height() - ch) / 2, cw, ch);
    }
    void drawInfoScrollbar(QPainter& g, const QRectF& card, qreal s,
                           const Palette& pal, qreal contentH,
                           qreal scroll) const {
        qreal maxScroll = contentH - card.height();
        if (maxScroll <= 0) return;
        qreal hs = std::min(s, qreal(1.25));
        qreal trackH = card.height() - 104 * hs;
        qreal thumbH = std::max(28 * hs, trackH * card.height() / contentH);
        qreal thumbY = card.y() + 88 * hs +
                       (trackH - thumbH) * (scroll / maxScroll);
        fillRound(g, QRectF(card.right() - 12 * hs, thumbY, 4 * hs, thumbH),
                  2 * hs, pal.tertiary);
    }

    static qreal sessRankingScale(qreal s) {
        return std::min(s, qreal(1.2));
    }
    struct SessRankingGeom {
        qreal cs = 1;
        bool twoCol = false;
        int vis = 0;
        qreal plotH = 150;
        qreal cardW = 0;
        qreal cardH = 0;
    };
    SessRankingGeom sessRankingGeom(qreal s) const {
        SessRankingGeom gm;
        gm.cs = sessRankingScale(s);
        gm.cardW = std::min(920 * gm.cs, width() * 0.90);
        gm.twoCol = gm.cardW >= 720 * gm.cs;
        const bool empty = m_sessions.empty();
        const int maxVis = empty ? 0
                                 : std::min(int(m_sessions.size()),
                                            gm.twoCol ? 7 : 5);
        const qreal avail = (height() - 32 * gm.cs) / gm.cs;

        auto heightFor = [&](int vis, qreal plotH) {
            const qreal chart = 48 + plotH + 16 + 40;
            if (gm.twoCol) {
                const qreal left = empty ? chart : vis * 62 + 64;
                qreal base = 84 + std::max(left, chart) + 24;
                if (m_exportMenu) {

                    const qreal offset =
                        std::max(qreal(0), (left - chart) / 2);
                    base = std::max(base,
                                    84 + offset + chart + 6 + 40 + 24);
                }
                return base;
            }
            return 84 + (empty ? 104 : vis * 62 + 64) + 10 + chart +
                   24 + (m_exportMenu ? 46 : 0);
        };
        gm.vis = maxVis;
        gm.plotH = gm.twoCol ? 220 : 150;
        while (gm.vis > 1 && heightFor(gm.vis, gm.plotH) > avail + 0.5)
            --gm.vis;
        const qreal minPlot = gm.twoCol ? 140 : 96;
        while (gm.plotH > minPlot &&
               heightFor(gm.vis, gm.plotH) > avail + 0.5)
            gm.plotH = std::max(minPlot, gm.plotH - 6);
        gm.cardH = heightFor(gm.vis, gm.plotH);
        const qreal maxH = (height() - 16 * gm.cs) / gm.cs;
        if (gm.cardH > maxH)
            gm.cardH = std::max(qreal(240), maxH);
        return gm;
    }
    int sessRankingVisible(qreal s) const {
        return sessRankingGeom(s).vis;
    }
    QRectF sessRankingCard(qreal s) const {
        SessRankingGeom gm = sessRankingGeom(s);
        qreal ch = gm.cardH * gm.cs;
        return QRectF((width() - gm.cardW) / 2, (height() - ch) / 2,
                      gm.cardW, ch);
    }
    QRectF sessRankingLeftCol(const QRectF& card, qreal s,
                              qreal cs) const {
        SessRankingGeom gm = sessRankingGeom(s);
        qreal w = card.width() - 48 * cs;
        if (gm.twoCol) {
            qreal contentUnits = card.width() / cs - 48;
            w = std::clamp(contentUnits * 0.46, qreal(300),
                           qreal(430)) * cs;
        }
        return QRectF(card.x() + 24 * cs, card.y() + 84 * cs, w,
                      card.height() - 108 * cs);
    }
    QRectF sessRankingRightCol(const QRectF& card, qreal s,
                               qreal cs) const {
        SessRankingGeom gm = sessRankingGeom(s);
        if (!gm.twoCol) return sessRankingLeftCol(card, s, cs);
        QRectF left = sessRankingLeftCol(card, s, cs);
        qreal w = card.width() - 48 * cs - left.width() - 48 * cs;
        return QRectF(card.right() - 24 * cs - w, left.y(), w,
                      left.height());
    }
    QRectF sessRankingRow(const QRectF& card, int row, qreal s,
                          qreal cs) const {
        QRectF left = sessRankingLeftCol(card, s, cs);
        return QRectF(left.x(),
                      left.y() + (row - m_sessScroll) * 62 * cs,
                      left.width(), 56 * cs);
    }

    QRectF sessRankingTotalRect(const QRectF& card, qreal s,
                                qreal cs) const {
        QRectF left = sessRankingLeftCol(card, s, cs);
        int vis = sessRankingVisible(s);
        return QRectF(left.x(), left.y() + (vis * 62 + 8) * cs,
                      left.width(), 56 * cs);
    }
    QRectF sessRankingCloseRect(const QRectF& card, qreal cs) const {
        return QRectF(card.right() - 58 * cs, card.y() + 18 * cs,
                      34 * cs, 34 * cs);
    }

    qreal sessRankingChartTop(const QRectF& card, qreal s,
                              qreal cs) const {
        SessRankingGeom gm = sessRankingGeom(s);
        if (gm.twoCol) {
            qreal chart = 48 + gm.plotH + 16 + 40;
            qreal left = m_sessions.empty()
                             ? chart
                             : gm.vis * 62 + 64;
            qreal offset = std::max(qreal(0), (left - chart) / 2);
            return card.y() + (84 + offset) * cs;
        }
        qreal list = m_sessions.empty() ? 104 : gm.vis * 62 + 64;
        return card.y() + (84 + list + 10) * cs;
    }

    std::pair<qint64, qint64> sessRankingTotals() const {
        qint64 total = 0, today = 0;
        for (int i = 0; i < int(m_sessions.size()); ++i) {
            total += sessDisplayTotalMs(i);
            today += sessDisplayTodayMs(i);
        }
        return {total, today};
    }

    QRectF sessRankingExportRect(const QRectF& card, qreal s,
                                 qreal cs) const {
        SessRankingGeom gm = sessRankingGeom(s);
        QRectF right = sessRankingRightCol(card, s, cs);
        qreal bw = std::min(180 * cs, right.width());
        return QRectF(right.center().x() - bw / 2,
                      sessRankingChartTop(card, s, cs) +
                          (48 + gm.plotH + 16) * cs,
                      bw, 40 * cs);
    }

    QRectF sessRankingPeriodRect(const QRectF& card, qreal s,
                                 qreal cs) const {
        QRectF right = sessRankingRightCol(card, s, cs);
        qreal bw = std::min(168 * cs, right.width() * 0.58);
        return QRectF(right.right() - bw,
                      sessRankingChartTop(card, s, cs) + 6 * cs, bw,
                      32 * cs);
    }

    QRectF rankingPeriodMenuRect(qreal s) const {
        qreal cs = sessRankingScale(s);
        QRectF btn = sessRankingPeriodRect(sessRankingCard(s), s, cs);
        return QRectF(btn.x(), btn.bottom() + 6 * cs, btn.width(),
                      (4 * 34 + 8) * cs);
    }
    QRectF rankingPeriodOptionRect(qreal s, int idx) const {
        qreal cs = sessRankingScale(s);
        QRectF menu = rankingPeriodMenuRect(s);
        return QRectF(menu.x() + 4 * cs,
                      menu.y() + (4 + idx * 34) * cs,
                      menu.width() - 8 * cs, 34 * cs);
    }
    QString sessChartPeriodLabel(int period) const {
        switch (std::clamp(period, 0, 3)) {
            case 1: return T("Last 30 days", "Últimos 30 dias");
            case 2: return T("Last 3 months", "Últimos 3 meses");
            case 3: return T("Last 1 year", "Último 1 ano");
            default: return T("Last 7 days", "Últimos 7 dias");
        }
    }

    std::vector<std::vector<qint64>> sessChartSegments(
            int period, std::vector<QDate>* starts = nullptr) const {
        period = std::clamp(period, 0, 3);
        int n = period == 1 ? 30 : period == 2 ? 13 : period == 3 ? 12 : 7;
        QDate today = QDate::currentDate();
        std::vector<QDate> bucketStarts;
        bucketStarts.resize(size_t(n));
        QDate firstMonth(today.year(), today.month(), 1);
        firstMonth = firstMonth.addMonths(-11);
        QDate rangeStart = period == 2 ? today.addDays(-90)
                                       : today.addDays(-(n - 1));
        for (int b = 0; b < n; ++b)
            bucketStarts[size_t(b)] =
                period == 3 ? firstMonth.addMonths(b)
                : period == 2 ? rangeStart.addDays(b * 7)
                              : rangeStart.addDays(b);
        if (starts) *starts = bucketStarts;
        std::vector<std::vector<qint64>> buckets(
            size_t(n), std::vector<qint64>(m_sessions.size(), 0));
        for (size_t i = 0; i < m_sessions.size(); ++i) {
            for (auto it = m_sessions[i].days.constBegin();
                 it != m_sessions[i].days.constEnd(); ++it) {
                QDate date = QDate::fromString(it.key(), Qt::ISODate);
                if (!date.isValid() || date > today) continue;
                int b;
                if (period == 3)
                    b = (date.year() * 12 + date.month()) -
                        (firstMonth.year() * 12 + firstMonth.month());
                else if (period == 2) {
                    qint64 diff = rangeStart.daysTo(date);
                    b = diff < 0 ? -1 : int(diff / 7);
                } else
                    b = int(rangeStart.daysTo(date));
                if (b >= 0 && b < n) buckets[size_t(b)][i] += it.value();
            }
        }
        if (m_activeSession >= 0 &&
            m_activeSession < int(m_sessions.size()))
            buckets[size_t(n - 1)][size_t(m_activeSession)] +=
                sessLiveExtraMs(m_activeSession);
        return buckets;
    }

    std::vector<std::vector<qint64>> sessWeekSegments() const {
        return sessChartSegments(0);
    }

    struct SessChartPlot {
        QRectF plot;
        qreal baseY = 0, topY = 0, slotW = 0, barW = 0;
        std::vector<QDate> starts;
        std::vector<std::vector<qint64>> buckets;
        std::vector<qint64> totals;
        qint64 maxMs = 0;
    };
    SessChartPlot sessChartPlot(qreal s) const {
        SessRankingGeom gm = sessRankingGeom(s);
        qreal cs = gm.cs;
        QRectF card = sessRankingCard(s);
        QRectF right = sessRankingRightCol(card, s, cs);
        SessChartPlot cp;
        cp.plot = QRectF(right.x(),
                         sessRankingChartTop(card, s, cs) + 48 * cs,
                         right.width(), gm.plotH * cs);
        cp.baseY = cp.plot.bottom() - 24 * cs;
        cp.topY = cp.plot.y() + 24 * cs;
        cp.buckets = sessChartSegments(m_chartPeriod, &cp.starts);
        int n = int(cp.buckets.size());
        cp.totals.assign(size_t(n), 0);
        for (int d = 0; d < n; ++d) {
            for (qint64 v : cp.buckets[size_t(d)])
                cp.totals[size_t(d)] += v;
            cp.maxMs = std::max(cp.maxMs, cp.totals[size_t(d)]);
        }
        cp.slotW = n > 0 ? cp.plot.width() / n : cp.plot.width();

        cp.barW = m_chartPeriod == 1
                      ? cp.slotW * 0.62
                      : std::min(44 * cs, cp.slotW * 0.62);
        return cp;
    }

    bool sessChartSegmentRect(qreal s, int bucket, int session,
                              QRectF& rect, qint64& ms) const {
        SessChartPlot cp = sessChartPlot(s);
        int n = int(cp.buckets.size());
        if (bucket < 0 || bucket >= n || session < 0 ||
            session >= int(m_sessions.size()) || cp.maxMs <= 0)
            return false;
        qint64 total = cp.totals[size_t(bucket)];
        ms = cp.buckets[size_t(bucket)][size_t(session)];
        if (total <= 0 || ms <= 0) return false;
        qreal totalH = (cp.baseY - cp.topY) * qreal(total) / cp.maxMs;
        qreal cx = cp.plot.x() + cp.slotW * (bucket + 0.5);
        qreal y = cp.baseY;
        for (int i = 0; i <= session; ++i) {
            qint64 v = cp.buckets[size_t(bucket)][size_t(i)];
            if (v <= 0) continue;
            qreal segH = totalH * qreal(v) / qreal(total);
            if (i == session) {
                rect = QRectF(cx - cp.barW / 2, y - segH, cp.barW,
                              segH);
                return true;
            }
            y -= segH;
        }
        return false;
    }

    bool sessChartSegmentHit(qreal s, const QPointF& p, int& bucket,
                             int& session) const {
        SessChartPlot cp = sessChartPlot(s);
        qreal cs = sessRankingScale(s);
        int n = int(cp.buckets.size());
        if (cp.maxMs <= 0 || m_sessions.empty()) return false;
        for (int pass = 0; pass < 2; ++pass) {
            for (int d = 0; d < n; ++d) {
                qint64 total = cp.totals[size_t(d)];
                if (total <= 0) continue;
                qreal totalH =
                    (cp.baseY - cp.topY) * qreal(total) / cp.maxMs;
                qreal cx = cp.plot.x() + cp.slotW * (d + 0.5);
                qreal x = pass == 0 ? cx - cp.barW / 2
                                    : cx - cp.slotW / 2;
                qreal w = pass == 0 ? cp.barW : cp.slotW;
                if (p.x() < x || p.x() > x + w) continue;
                qreal y = cp.baseY;
                for (size_t i = 0; i < m_sessions.size(); ++i) {
                    qint64 v = cp.buckets[size_t(d)][i];
                    if (v <= 0) continue;
                    qreal segH = totalH * qreal(v) / qreal(total);
                    qreal pad = pass == 0 ? 0 : 3 * cs;
                    if (p.y() >= y - segH - pad && p.y() <= y + pad) {
                        bucket = d;
                        session = int(i);
                        return true;
                    }
                    y -= segH;
                }
            }
        }
        return false;
    }
    QColor sessChartSegmentColor(int session,
                                 const Palette& pal) const {
        static const QColor kSeg[] = {
            QColor(80, 227, 194), QColor(108, 178, 245),
            QColor(177, 140, 255), QColor(255, 184, 107),
            QColor(255, 126, 182), QColor(77, 208, 216),
            QColor(245, 215, 110), QColor(156, 204, 101)};
        if (session == 0) return pal.green;
        QColor c = kSeg[session % 8];
        if (!m_dark) c = c.darker(118);
        return c;
    }
    void clearChartTip() {
        m_chartTipBucket = -1;
        m_chartTipSession = -1;
        m_chartTipPinned = false;
    }
    static QString sessChartFormatMs(qint64 ms) {
        qint64 mins = ms / 60000;
        if (mins < 60) return QString::asprintf("%lldm", (long long)mins);
        if (mins % 60 == 0)
            return QString::asprintf("%lldh", (long long)(mins / 60));
        return QString::asprintf("%lldh%02lld", (long long)(mins / 60),
                                 (long long)(mins % 60));
    }
    static QString sessCsvField(const QString& v) {
        if (!v.contains(';') && !v.contains('"') && !v.contains('\n'))
            return v;
        QString out = v;
        out.replace('"', QStringLiteral("\"\""));
        return '"' + out + '"';
    }

    QString sessSessionsCsv() const {
        if (m_sessions.empty()) return QString();
        static const char* kCsvHeader[6] = {
            "Date;Session;Time;Starts\n",
            "Data;Sessão;Tempo;Inícios\n",
            "Fecha;Sesión;Tiempo;Inicios\n",
            "Date;Session;Temps;Démarrages\n",
            "Datum;Sitzung;Zeit;Starts\n",
            "Data;Sessione;Tempo;Avvii\n"};
        QString out = QString::fromUtf8(
            kCsvHeader[std::clamp(m_lang, 0, 5)]);
        QMap<QString, std::vector<std::pair<QString, qint64>>> byDate;
        QString today = sessTodayKey();
        for (size_t i = 0; i < m_sessions.size(); ++i) {
            const Session& se = m_sessions[i];
            for (auto it = se.days.begin(); it != se.days.end(); ++it) {
                qint64 ms = it.value();
                if (it.key() == today) ms += sessLiveExtraMs(int(i));
                byDate[it.key()].push_back({se.name, ms});
            }
            if (!se.days.contains(today) && sessLiveExtraMs(int(i)) > 0)
                byDate[today].push_back({se.name, sessLiveExtraMs(int(i))});
        }
        for (auto it = byDate.begin(); it != byDate.end(); ++it) {
            auto& rows = it.value();
            std::sort(rows.begin(), rows.end(),
                      [](const auto& a, const auto& b) {
                          return a.first.compare(b.first,
                                                 Qt::CaseInsensitive) < 0;
                      });
            for (const auto& r : rows)
                out += it.key() + ';' + sessCsvField(r.first) + ';' +
                       FormatMain(r.second) + ";\n";
        }
        out += '\n';
        for (size_t i = 0; i < m_sessions.size(); ++i) {
            const Session& se = m_sessions[i];
            out += T("Total", "Total") + ';' + sessCsvField(se.name) + ';' +
                   FormatMain(sessDisplayTotalMs(int(i))) + ';' +
                   QString::number(se.starts) + '\n';
        }
        return out;
    }

    std::vector<int> sessRankingOrder() const {
        std::vector<int> order;
        for (int i = 0; i < int(m_sessions.size()); ++i) order.push_back(i);
        std::sort(order.begin(), order.end(), [this](int a, int b) {
            qint64 ta = sessDisplayTotalMs(a), tb = sessDisplayTotalMs(b);
            if (ta != tb) return ta > tb;
            return m_sessions[a].name.compare(m_sessions[b].name,
                                              Qt::CaseInsensitive) < 0;
        });
        return order;
    }

    void drawBookIcon(QPainter& g, const QPointF& c, qreal s,
                      const QColor& fg) {
        g.save();
        g.translate(c);
        g.scale(s, s);
        g.setPen(QPen(fg, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        QPainterPath book;
        book.moveTo(0, -6);
        book.cubicTo(-3, -8, -7, -8, -10, -7);
        book.lineTo(-10, 7);
        book.cubicTo(-7, 6, -3, 6, 0, 8);
        book.cubicTo(3, 6, 7, 6, 10, 7);
        book.lineTo(10, -7);
        book.cubicTo(7, -8, 3, -8, 0, -6);
        g.drawPath(book);
        g.drawLine(QPointF(0, -6), QPointF(0, 8));
        g.restore();
    }
    void drawSessionPill(QPainter& g, const Layout& L, const Palette& pal,
                         qreal s) {
        bool hov = m_hover == BTN_SESSION_PILL || m_sessUi == SESS_DROPDOWN;
        QRectF r = L.sessionPill;
        fillRound(g, r, r.height() / 2, hov ? pal.hoverBg : pal.surface);
        strokeRound(g, r, r.height() / 2, pal.border);
        qreal cy = r.center().y();

        QRectF chip(r.x() + 4 * s, cy - 12 * s, 24 * s, 24 * s);
        fillRound(g, chip, 12 * s, hov ? pal.surface : pal.hoverBg);
        strokeRound(g, chip, 12 * s, pal.border);
        drawBookIcon(g, chip.center(), s * 0.72, pal.secondary);

        QString label = T("Study session:", "Sessão de estudo:");
        while (label.endsWith(':') || label.endsWith(' ')) label.chop(1);
        label = label.toUpper();
        QFont fLabel = fontMedium(10.5 * s);
        QFont fName = font(13 * s, true);
        QFontMetricsF fmLabel(fLabel, g.device());
        QFontMetricsF fmName(fName, g.device());
        qreal textX = r.x() + 38 * s;
        qreal chevZone = 34 * s;
        qreal avail = r.width() - 38 * s - chevZone - 6 * s;
        qreal labelW = fmLabel.horizontalAdvance(label) + 6 * s;
        qreal divGap = 10 * s;
        if (labelW + divGap + 40 * s > avail)
            labelW = std::max(0.0, avail - divGap - 40 * s);
        textIn(g, fmLabel.elidedText(label, Qt::ElideRight, int(labelW)),
               fLabel, pal.tertiary,
               QRectF(textX, r.y(), labelW, r.height()), Qt::AlignLeft);
        g.setPen(QPen(pal.border, 1.0 * s));
        qreal divX = textX + labelW + divGap / 2;
        g.drawLine(QPointF(divX, cy - 8 * s), QPointF(divX, cy + 8 * s));
        qreal nameX = textX + labelW + divGap;
        qreal nameW = r.right() - chevZone - 4 * s - nameX;
        textIn(g, fmName.elidedText(activeSessionName(), Qt::ElideRight,
                                    int(nameW)),
               fName, pal.text, QRectF(nameX, r.y(), nameW, r.height()),
               Qt::AlignLeft);

        qreal chevDivX = r.right() - chevZone;
        g.drawLine(QPointF(chevDivX, cy - 8 * s),
                   QPointF(chevDivX, cy + 8 * s));
        drawChevronDown(g, QPointF(r.right() - 17 * s, cy), s * 1.15,
                        pal.secondary);
        drawSessionInfoButton(g, L, pal, s);
        drawRankingButton(g, L, pal, s);
    }

    void drawSessionInfoButton(QPainter& g, const Layout& L,
                               const Palette& pal, qreal s) {
        bool hov = m_hover == BTN_SESSION_INFO || m_sessUi == SESS_INFO;
        QRectF r = L.sessionInfoBtn;
        fillRound(g, r, r.height() / 2, hov ? pal.hoverBg : pal.surface);
        strokeRound(g, r, r.height() / 2, pal.border);
        textIn(g, QStringLiteral("?"), font(13.5 * s, true),
               hov ? pal.text : pal.secondary, r);
    }

    void drawRankingButton(QPainter& g, const Layout& L,
                           const Palette& pal, qreal s) {
        bool hov = m_hover == BTN_RANKING || m_sessUi == SESS_RANKING;
        QRectF r = L.rankingBtn;

        QColor fill = pal.green;
        fill.setAlpha(m_dark ? (hov ? 34 : 20) : (hov ? 30 : 18));
        QColor border = pal.green;
        border.setAlpha(hov ? 110 : 70);
        fillRound(g, r, r.height() / 2, pal.surface);
        fillRound(g, r, r.height() / 2, fill);
        strokeRound(g, r, r.height() / 2, border);
        QPointF c = r.center();
        g.save();
        g.translate(c);
        g.scale(s, s);
        QColor icon = pal.text;
        g.setPen(QPen(icon, 1.4, Qt::SolidLine,
                      Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);

        QPainterPath cup;
        cup.moveTo(-6, -8);
        cup.lineTo(6, -8);
        cup.cubicTo(6, -2, 4, 2, 0, 2);
        cup.cubicTo(-4, 2, -6, -2, -6, -8);
        g.drawPath(cup);

        g.drawArc(QRectF(-10, -8, 5, 7), 90 * 16, 180 * 16);
        g.drawArc(QRectF(5, -8, 5, 7), -90 * 16, 180 * 16);

        g.drawLine(QPointF(0, 2), QPointF(0, 6));
        g.drawLine(QPointF(-5, 8.5), QPointF(5, 8.5));
        g.drawLine(QPointF(-3.5, 6), QPointF(3.5, 6));
        g.restore();
    }

    void drawSessionRow(QPainter& g, const QRectF& r, int idx, bool selected,
                        bool hovered, bool showIcons, const Palette& pal,
                        qreal s, const QFont&, const QFont& fRowSemi,
                        const QFont& fSmall) {
        if (selected) fillRound(g, r, 10 * s, pal.hoverBg);
        else if (hovered) fillRound(g, r, 10 * s, pal.hoverBg);
        if (selected) strokeRound(g, r, 10 * s, pal.border);
        qreal tx = r.x() + 14 * s;
        if (selected) {
            QPointF c(tx + 6 * s, r.center().y());
            g.setPen(QPen(pal.green, 2 * s, Qt::SolidLine, Qt::RoundCap,
                          Qt::RoundJoin));
            g.drawLine(c + QPointF(-6, 0) * s, c + QPointF(-2, 4.5) * s);
            g.drawLine(c + QPointF(-2, 4.5) * s, c + QPointF(6.5, -5) * s);
        }
        tx += 24 * s;
        QString name = idx < 0 ? T("Free", "Livre") : m_sessions[idx].name;
        qreal iconsW = (showIcons && idx >= 0) ? 64 * s : 0;
        qreal totalsW = idx >= 0 ? 118 * s : 0;
        QFontMetricsF fm(fRowSemi);
        QString elided = fm.elidedText(
            name, Qt::ElideRight,
            int(r.width() - (tx - r.x()) - iconsW - totalsW - 10 * s));
        textIn(g, elided, fRowSemi, pal.text,
               QRectF(tx, r.y(), r.width(), r.height()), Qt::AlignLeft);
        if (idx >= 0) {
            qreal rx = r.right() - iconsW - 12 * s;
            qreal lineH = r.height() / 2;
            textIn(g, sessFormatMs(sessDisplayTotalMs(idx)), fRowSemi,
                   pal.text,
                   QRectF(rx - 118 * s, r.y() + 1 * s, 118 * s, lineH),
                   Qt::AlignRight);
            textIn(g, T("today ", "hoje ") +
                          sessFormatMs(sessDisplayTodayMs(idx)),
                   fSmall, pal.tertiary,
                   QRectF(rx - 118 * s, r.y() + lineH - 1 * s, 118 * s,
                          lineH),
                   Qt::AlignRight);
        } else {
            textIn(g, T("counts nothing", "não conta nada"), fSmall,
                   pal.tertiary,
                   QRectF(r.right() - 140 * s, r.y(), 128 * s, r.height()),
                   Qt::AlignRight);
        }
        if (showIcons && idx >= 0) {

            QPointF pc(r.right() - 46 * s, r.center().y());
            QPointF tc(r.right() - 18 * s, r.center().y());
            bool ph = m_sessHoverKind == 3 && m_sessHoverIdx == idx;
            bool th = m_sessHoverKind == 4 && m_sessHoverIdx == idx;
            if (ph) fillRound(g, QRectF(pc.x() - 13 * s, pc.y() - 13 * s,
                                        26 * s, 26 * s), 7 * s, pal.surface);
            if (th) fillRound(g, QRectF(tc.x() - 13 * s, tc.y() - 13 * s,
                                        26 * s, 26 * s), 7 * s, pal.surface);

            g.save(); g.translate(pc); g.scale(s, s);
            g.setPen(QPen(ph ? pal.text : pal.tertiary, 1.4, Qt::SolidLine,
                          Qt::RoundCap, Qt::RoundJoin));
            g.setBrush(Qt::NoBrush);
            QPainterPath pencil;
            pencil.moveTo(-7, 7);
            pencil.lineTo(-0.4, 3.9);
            pencil.lineTo(6, -2.5);
            pencil.lineTo(2.5, -6);
            pencil.lineTo(-3.9, 0.4);
            pencil.closeSubpath();
            g.drawPath(pencil);
            g.drawLine(QPointF(4.6, -1.1), QPointF(1.1, -4.6));
            g.drawLine(QPointF(-7, 7), QPointF(-4.9, 4.9));
            g.restore();
            g.save(); g.translate(tc); g.scale(s, s);
            g.setPen(QPen(th ? pal.red : pal.tertiary, 1.4, Qt::SolidLine,
                          Qt::RoundCap, Qt::RoundJoin));
            g.setBrush(Qt::NoBrush);
            g.drawLine(QPointF(-6, -4), QPointF(6, -4));
            g.drawLine(QPointF(-2.5, -4), QPointF(-2.5, -7));
            g.drawLine(QPointF(2.5, -4), QPointF(2.5, -7));
            g.drawLine(QPointF(-2.5, -7), QPointF(2.5, -7));
            QPainterPath bin;
            bin.moveTo(-4.5, -4); bin.lineTo(-3.5, 7);
            bin.lineTo(3.5, 7); bin.lineTo(4.5, -4);
            g.drawPath(bin);
            g.restore();
        }
    }
    void drawSessButton(QPainter& g, const QRectF& r, const QString& label,
                        bool primary, bool hovered, const Palette& pal,
                        qreal s, const QFont& fBtn) {
        fillRound(g, r, 10 * s,
                  primary ? (hovered ? pal.primaryHover : pal.primaryBg)
                          : (hovered ? pal.hoverBg : pal.bg));
        if (!primary) strokeRound(g, r, 10 * s, pal.border);
        textIn(g, label, fBtn, primary ? pal.primaryText : pal.text, r);
    }

    void drawChartTip(QPainter& g, const QRectF& card, qreal s,
                      qreal cs, const Palette& pal) {
        if (m_chartTipBucket < 0 || m_exportMenu || m_periodMenu)
            return;
        QRectF seg;
        qint64 ms = 0;
        if (!sessChartSegmentRect(s, m_chartTipBucket,
                                  m_chartTipSession, seg, ms))
            return;
        QString name = m_sessions[size_t(m_chartTipSession)].name;
        QString time = sessFormatMs(ms);
        QFont fName = font(13.5 * cs, true);
        QFont fTime = font(13 * cs, true);
        qreal nameW = QFontMetricsF(fName, g.device())
                          .horizontalAdvance(name);
        qreal timeW = QFontMetricsF(fTime, g.device())
                          .horizontalAdvance(time);
        qreal tipW = std::min(card.width() - 16 * cs,
                              std::max(nameW + 46 * cs,
                                       timeW + 28 * cs));
        qreal tipH = 58 * cs;
        QPointF anchor = m_chartTipPos.x() >= 0 ? m_chartTipPos
                                                : seg.center();
        qreal x = anchor.x() + 14 * cs;
        qreal y = anchor.y() - tipH - 12 * cs;
        if (y < card.y() + 8 * cs) y = anchor.y() + 16 * cs;
        x = std::clamp(x, card.x() + 8 * cs,
                       card.right() - 8 * cs - tipW);
        y = std::clamp(y, card.y() + 8 * cs,
                       card.bottom() - 8 * cs - tipH);
        QRectF tip(x, y, tipW, tipH);
        fillRound(g, tip.translated(0, 4 * cs), 10 * cs,
                  QColor(0, 0, 0, 110));
        fillRound(g, tip, 10 * cs, pal.hoverBg);
        strokeRound(g, tip, 10 * cs, pal.border);
        QColor dot = sessChartSegmentColor(m_chartTipSession, pal);
        fillRound(g, QRectF(tip.x() + 12 * cs, tip.y() + 13 * cs,
                            10 * cs, 10 * cs),
                  5 * cs, dot);
        QString elided = QFontMetricsF(fName, g.device()).elidedText(
            name, Qt::ElideRight, int(tipW - 42 * cs));
        textIn(g, elided, fName, pal.text,
               QRectF(tip.x() + 30 * cs, tip.y() + 6 * cs,
                      tipW - 42 * cs, 24 * cs),
               Qt::AlignLeft);
        textIn(g, time, fTime, pal.secondary,
               QRectF(tip.x() + 12 * cs, tip.y() + 30 * cs,
                      tipW - 24 * cs, 22 * cs),
               Qt::AlignLeft);
    }

    void drawRankingChart(QPainter& g, const QRectF& card, qreal s,
                          qreal cs, const Palette& pal) {
        SessRankingGeom gm = sessRankingGeom(s);
        QRectF right = sessRankingRightCol(card, s, cs);
        qreal hx = right.x();
        qreal sectionY = sessRankingChartTop(card, s, cs);

        if (!gm.twoCol) {
            g.setPen(QPen(pal.border, 1 * cs));
            g.drawLine(QPointF(hx, sectionY - 5 * cs),
                       QPointF(right.right(), sectionY - 5 * cs));
        }
        QRectF periodBtn = sessRankingPeriodRect(card, s, cs);
        textIn(g, sessChartPeriodLabel(m_chartPeriod),
               titleFont(16 * cs), pal.text,
               QRectF(hx, sectionY + 6 * cs,
                      periodBtn.x() - hx - 10 * cs, 32 * cs),
               Qt::AlignLeft);

        {
            bool hov = m_sessHoverKind == 16 || m_periodMenu;
            fillRound(g, periodBtn, periodBtn.height() / 2,
                      hov ? pal.hoverBg : pal.surface);
            strokeRound(g, periodBtn, periodBtn.height() / 2,
                        pal.border);
            QColor fg = hov ? pal.text : pal.secondary;
            textIn(g, sessChartPeriodLabel(m_chartPeriod),
                   font(12.5 * cs, true), fg,
                   QRectF(periodBtn.x() + 12 * cs, periodBtn.y(),
                          periodBtn.width() - 36 * cs,
                          periodBtn.height()),
                   Qt::AlignLeft);
            drawChevronDown(
                g, QPointF(periodBtn.right() - 15 * cs,
                           periodBtn.center().y()), cs, fg);
        }
        SessChartPlot cp = sessChartPlot(s);
        const auto& starts = cp.starts;
        const auto& buckets = cp.buckets;
        const auto& totals = cp.totals;
        int n = int(buckets.size());
        qint64 maxMs = cp.maxMs;
        QRectF plot = cp.plot;
        qreal baseY = cp.baseY;
        qreal topY = cp.topY;

        QColor grid = pal.border;
        grid.setAlpha(m_dark ? 110 : 160);
        g.setPen(QPen(grid, 1 * cs, Qt::DashLine));
        g.drawLine(QPointF(plot.x(), topY),
                   QPointF(plot.right(), topY));
        g.setPen(QPen(pal.border, 1 * cs));
        g.drawLine(QPointF(plot.x(), baseY),
                   QPointF(plot.right(), baseY));
        int tallest = 0;
        for (int d = 1; d < n; ++d)
            if (totals[size_t(d)] > totals[size_t(tallest)]) tallest = d;

        static const char* kDay[6][7] = {
            {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
            {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb"},
            {"Dom", "Lun", "Mar", "Mié", "Jue", "Vie", "Sáb"},
            {"Dim", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"},
            {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"},
            {"Dom", "Lun", "Mar", "Mer", "Gio", "Ven", "Sab"}};

        static const char* kMonth[6][12] = {
            {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
            {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
            {"E", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
            {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
            {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
            {"G", "F", "M", "A", "M", "G", "L", "A", "S", "O", "N", "D"}};
        qreal slotW = cp.slotW;
        qreal barW = cp.barW;
        const bool tipActive = m_chartTipBucket >= 0 &&
                               !m_exportMenu && !m_periodMenu;
        QFont fVal = font(11.5 * cs, true);
        QFont fDay = font(11.5 * cs, false);
        QFont fDaySemi = font(11.5 * cs, true);
        for (int d = 0; d < n; ++d) {
            qreal cx = plot.x() + slotW * (d + 0.5);
            qreal x = cx - barW / 2;
            bool isCurrent = d == n - 1;
            qint64 total = totals[size_t(d)];
            if (total > 0 && maxMs > 0) {
                qreal totalH = (baseY - topY) * qreal(total) / maxMs;
                qreal y = baseY;

                g.save();
                QPainterPath clip;
                QRectF bar(x, baseY - totalH, barW, totalH);
                clip.addRoundedRect(bar, 4 * cs, 4 * cs);
                clip.addRect(QRectF(x, baseY - 4 * cs, barW, 4 * cs));
                g.setClipPath(clip);
                QRectF tipSeg;
                for (size_t i = 0; i < m_sessions.size(); ++i) {
                    qint64 v = buckets[size_t(d)][i];
                    if (v <= 0) continue;
                    qreal segH = totalH * qreal(v) / qreal(total);
                    QColor c = sessChartSegmentColor(int(i), pal);
                    bool isTip = tipActive && d == m_chartTipBucket &&
                                 int(i) == m_chartTipSession;
                    if (isTip) {
                        c = c.lighter(m_dark ? 128 : 112);
                        tipSeg = QRectF(x, y - segH, barW, segH);
                    } else if (tipActive) {
                        c.setAlpha(145);
                    }
                    g.fillRect(QRectF(x, y - segH, barW, segH + 1), c);
                    y -= segH;
                }
                g.restore();
                if (!tipSeg.isNull())
                    strokeRound(g,
                                tipSeg.adjusted(-1 * cs, -1 * cs,
                                                1 * cs, 1 * cs),
                                4 * cs, pal.text, 1.8 * cs);
                if (isCurrent) {
                    QPainterPath outline;
                    outline.addRoundedRect(bar, 4 * cs, 4 * cs);
                    g.setPen(QPen(pal.green, 1.6 * cs));
                    g.setBrush(Qt::NoBrush);
                    g.drawPath(outline);
                }
                if (d == tallest || isCurrent) {
                    qreal lw = std::max(slotW, 46 * cs);
                    qreal lx = std::clamp(cx - lw / 2, plot.x(),
                                          plot.right() - lw);
                    textIn(g, sessChartFormatMs(total), fVal,
                           isCurrent ? pal.green : pal.secondary,
                           QRectF(lx, bar.y() - 19 * cs, lw, 17 * cs));
                }
            } else {
                QColor tick = pal.tertiary;
                tick.setAlpha(110);
                fillRound(g, QRectF(x, baseY - 2.5 * cs, barW, 2.5 * cs),
                          1.25 * cs, tick);
            }

            QString xLabel;
            bool showLabel = true;
            if (m_chartPeriod == 0) {
                int dow = starts[size_t(d)].dayOfWeek() % 7;
                xLabel = QString::fromUtf8(
                    kDay[std::clamp(m_lang, 0, 5)][dow]);
            } else if (m_chartPeriod == 1) {
                showLabel = d % 5 == 0 || isCurrent;
                xLabel = QString::number(starts[size_t(d)].day());
            } else if (m_chartPeriod == 2) {
                showLabel = d % 2 == 0;
                xLabel = starts[size_t(d)].toString(
                    QStringLiteral("d/M"));
            } else {
                int mon = starts[size_t(d)].month() - 1;
                xLabel = QString::fromUtf8(
                    kMonth[std::clamp(m_lang, 0, 5)][mon]);
            }
            if (showLabel) {
                qreal lw = std::max(slotW, 30 * cs);
                qreal lx = std::clamp(cx - lw / 2, plot.x(),
                                      plot.right() - lw);
                textIn(g, xLabel, isCurrent ? fDaySemi : fDay,
                       isCurrent ? pal.green : pal.tertiary,
                       QRectF(lx, baseY + 4 * cs, lw, 17 * cs));
            }
        }

        QRectF btn = sessRankingExportRect(card, s, cs);
        bool enabled = !m_sessions.empty();
        bool hov = enabled && (m_sessHoverKind == 14 || m_exportMenu);
        fillRound(g, btn, btn.height() / 2,
                  hov ? pal.hoverBg : pal.surface);
        QColor border = pal.border;
        if (!enabled) border.setAlpha(110);
        strokeRound(g, btn, btn.height() / 2, border);
        QString label = T("Export", "Exportar");
        QFont fChip = font(13 * cs, true);
        qreal lw = QFontMetricsF(fChip).horizontalAdvance(label);
        qreal groupW = 15 * cs + 6 * cs + lw + 16 * cs;
        qreal gx = btn.x() + (btn.width() - groupW) / 2;
        QColor fg = !enabled ? pal.tertiary
                             : hov ? pal.text : pal.secondary;
        if (!enabled) fg.setAlpha(110);
        QPointF ic(gx + 7.5 * cs, btn.center().y());
        g.save();
        g.translate(ic);
        g.scale(cs, cs);
        g.setPen(QPen(fg, 1.4, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawLine(QPointF(0, -6), QPointF(0, 3));
        g.drawLine(QPointF(-3.5, 0), QPointF(0, 3.5));
        g.drawLine(QPointF(3.5, 0), QPointF(0, 3.5));
        g.drawLine(QPointF(-6, 3), QPointF(-6, 6));
        g.drawLine(QPointF(-6, 6), QPointF(6, 6));
        g.drawLine(QPointF(6, 6), QPointF(6, 3));
        g.restore();
        textIn(g, label, fChip, fg,
               QRectF(gx + 21 * cs, btn.y(), lw + 4, btn.height()),
               Qt::AlignLeft);
        drawChevronDown(g, QPointF(gx + 21 * cs + lw + 10 * cs,
                                   btn.center().y()), cs, fg);
        drawChartTip(g, card, s, cs, pal);
    }
    void paintSessionUi(QPainter& g, const Layout& L, const Palette& pal,
                        qreal s, const QFont& fBtn, const QFont& fSmall,
                        const QFont& fSmallSemi, const QFont& fRow,
                        const QFont& fRowSemi) {
        if (m_sessUi == SESS_DROPDOWN) {
            QRectF panel = sessPanelRect(L, s);
            fillRound(g, panel.translated(0, 4 * s), 14 * s,
                      QColor(0, 0, 0, 90));
            fillRound(g, panel, 14 * s, pal.surface);
            strokeRound(g, panel, 14 * s, pal.border);
            g.save();
            g.setClipRect(panel.adjusted(1, 1, -1, -1));
            int total = sessListCount() + 1;
            for (int row = 0; row < total; ++row) {
                QRectF r = sessRowRect(panel, row, s);
                if (r.bottom() < panel.y() || r.y() > panel.bottom())
                    continue;
                if (row == total - 1) {
                    bool hov = m_sessHoverKind == 5;
                    if (hov) fillRound(g, r, 10 * s, pal.hoverBg);
                    QPointF c(r.x() + 20 * s, r.center().y());
                    g.setPen(QPen(pal.secondary, 1.8 * s, Qt::SolidLine,
                                  Qt::RoundCap));
                    g.drawLine(c + QPointF(-6, 0) * s, c + QPointF(6, 0) * s);
                    g.drawLine(c + QPointF(0, -6) * s, c + QPointF(0, 6) * s);
                    textIn(g, T("New session", "Nova sessão"), fRowSemi,
                           pal.secondary,
                           QRectF(r.x() + 38 * s, r.y(), r.width(),
                                  r.height()), Qt::AlignLeft);
                } else {
                    int idx = row - 1;
                    drawSessionRow(g, r, idx, idx == m_activeSession,
                                   m_sessHoverKind == 2 &&
                                       m_sessHoverIdx == idx,
                                   true, pal, s, fRow, fRowSemi, fSmall);
                }
            }
            g.restore();
            return;
        }

        g.fillRect(rect(), QColor(0, 0, 0, 165));
        if (m_sessUi == SESS_RANKING) {
            SessRankingGeom gm = sessRankingGeom(s);
            qreal cs = gm.cs;
            QFont fTitleCs = titleFont(19 * cs);
            QFont fRowCs = font(15 * cs, false);
            QFont fRowSemiCs = font(15 * cs, true);
            QFont fTotalSemiCs = font(16 * cs, true);
            QFont fSmallCs = font(12.5 * cs, false);
            QRectF card = sessRankingCard(s);
            fillRound(g, card, 18 * cs, pal.surface);
            strokeRound(g, card, 18 * cs, pal.border);
            qreal hx = card.x() + 24 * cs;
            textIn(g, T("Session ranking", "Ranking de sessões"),
                   fTitleCs, pal.text,
                   QRectF(hx, card.y() + 16 * cs,
                          card.width() - 96 * cs, 34 * cs),
                   Qt::AlignLeft);
            textIn(g, T("Longest total time first",
                        "Maior tempo total primeiro"),
                   fSmallCs, pal.tertiary,
                   QRectF(hx, card.y() + 52 * cs,
                          card.width() - 72 * cs, 22 * cs),
                   Qt::AlignLeft);
            QRectF closeBtn = sessRankingCloseRect(card, cs);
            if (m_sessHoverKind == 13)
                fillRound(g, closeBtn, 8 * cs, pal.hoverBg);
            QPointF cc = closeBtn.center();
            g.setPen(QPen(pal.secondary, 1.7 * cs, Qt::SolidLine,
                          Qt::RoundCap));
            g.drawLine(cc + QPointF(-5.5, -5.5) * cs,
                       cc + QPointF(5.5, 5.5) * cs);
            g.drawLine(cc + QPointF(5.5, -5.5) * cs,
                       cc + QPointF(-5.5, 5.5) * cs);
            QRectF left = sessRankingLeftCol(card, s, cs);
            if (gm.twoCol) {
                QRectF right = sessRankingRightCol(card, s, cs);
                qreal dx = (left.right() + right.x()) / 2;
                g.setPen(QPen(pal.border, 1 * cs));
                g.drawLine(QPointF(dx, left.y() + 2 * cs),
                           QPointF(dx, card.bottom() - 24 * cs));
            }
            if (m_sessions.empty()) {
                QRectF note = gm.twoCol
                                  ? left.adjusted(8 * cs, 0, -8 * cs, 0)
                                  : QRectF(left.x(), left.y(),
                                           left.width(), 104 * cs);
                g.setFont(fRowCs);
                g.setPen(pal.tertiary);
                g.drawText(note, Qt::AlignCenter | Qt::TextWordWrap,
                           T("No sessions yet. Create one in the study "
                             "session pill above the modes.",
                             "Nenhuma sessão ainda. Crie uma no botão de "
                             "sessão de estudo acima dos modos."));
                drawRankingChart(g, card, s, cs, pal);
                return;
            }
            std::vector<int> order = sessRankingOrder();
            int vis = gm.vis;
            m_sessScroll = std::clamp(
                m_sessScroll, 0,
                std::max(0, int(order.size()) - vis));
            g.save();
            g.setClipRect(QRectF(left.x() - 4 * cs, left.y() - 4 * cs,
                                 left.width() + 8 * cs,
                                 vis * 62 * cs + 2 * cs));
            for (int row = 0; row < int(order.size()); ++row) {
                QRectF r = sessRankingRow(card, row, s, cs);
                if (r.bottom() < left.y() ||
                    r.y() > left.y() + vis * 62 * cs) continue;
                int idx = order[row];
                const Session& se = m_sessions[idx];
                if (idx == m_activeSession) {
                    fillRound(g, r, 12 * cs, pal.hoverBg);
                    strokeRound(g, r, 12 * cs, pal.border);
                }
                qreal tx = r.x() + 14 * cs;
                textIn(g, QString::asprintf("#%d", row + 1), fRowSemiCs,
                       row == 0 ? pal.text : pal.tertiary,
                       QRectF(tx, r.y() + 7 * cs, 42 * cs, 24 * cs),
                       Qt::AlignLeft);
                qreal nameX = r.x() + 58 * cs;
                qreal totalW = 132 * cs;
                qreal nameW = std::max(
                    qreal(0), r.right() - 14 * cs - totalW - nameX);
                QFontMetricsF fm(fRowSemiCs);
                QString elided = fm.elidedText(se.name, Qt::ElideRight,
                                               int(nameW));
                textIn(g, elided, fRowSemiCs, pal.text,
                       QRectF(nameX, r.y() + 7 * cs, nameW, 24 * cs),
                       Qt::AlignLeft);
                textIn(g, sessFormatMs(sessDisplayTotalMs(idx)),
                       fTotalSemiCs, pal.text,
                       QRectF(r.right() - 14 * cs - totalW,
                              r.y() + 6 * cs, totalW, 25 * cs),
                       Qt::AlignRight);
                QString startsLabel =
                    se.starts == 1 ? T("1 start", "1 início")
                                   : T("%1 starts", "%1 inícios")
                                         .arg(se.starts);
                textIn(g, T("today ", "hoje ") +
                              sessFormatMs(sessDisplayTodayMs(idx)) +
                              QString::fromUtf8("  ·  ") + startsLabel,
                       fSmallCs, pal.secondary,
                       QRectF(nameX, r.y() + 33 * cs,
                              r.width() - 72 * cs, 20 * cs),
                       Qt::AlignLeft);
            }
            g.restore();
            if (int(order.size()) > vis) {
                qreal trackH = vis * 62 * cs - 12 * cs;
                qreal thumbH = std::max(28 * cs,
                                        trackH * vis / order.size());
                qreal maxScroll = int(order.size()) - vis;
                qreal thumbY = left.y() + 6 * cs +
                               (trackH - thumbH) *
                                   (maxScroll > 0
                                        ? qreal(m_sessScroll) / maxScroll
                                        : 0);
                fillRound(g, QRectF(left.right() + 10 * cs, thumbY,
                                    3.5 * cs, thumbH),
                          1.75 * cs, pal.border);
            }

            {
                qreal slotY = left.y() + vis * 62 * cs;
                g.setPen(QPen(pal.border, 1 * cs));
                g.drawLine(QPointF(left.x(), slotY + 1 * cs),
                           QPointF(left.right(), slotY + 1 * cs));
                QRectF r = sessRankingTotalRect(card, s, cs);
                QColor fill = pal.green;
                fill.setAlpha(m_dark ? 30 : 34);
                QColor border = pal.green;
                border.setAlpha(150);
                fillRound(g, r, 12 * cs, pal.surface);
                fillRound(g, r, 12 * cs, fill);
                strokeRound(g, r, 12 * cs, border);
                auto sums = sessRankingTotals();
                qreal tx = r.x() + 14 * cs;
                qreal totalW = 132 * cs;
                textIn(g, T("Total", "Total"), fRowSemiCs, pal.text,
                       QRectF(tx, r.y() + 7 * cs,
                              r.right() - 14 * cs - totalW - tx,
                              24 * cs),
                       Qt::AlignLeft);
                textIn(g, sessFormatMs(sums.first), fTotalSemiCs,
                       pal.text,
                       QRectF(r.right() - 14 * cs - totalW,
                              r.y() + 6 * cs, totalW, 25 * cs),
                       Qt::AlignRight);
                textIn(g, T("today ", "hoje ") +
                              sessFormatMs(sums.second),
                       fSmallCs, pal.secondary,
                       QRectF(tx, r.y() + 33 * cs,
                              r.width() - 28 * cs, 20 * cs),
                       Qt::AlignLeft);
            }
            drawRankingChart(g, card, s, cs, pal);
            return;
        }
        if (m_sessUi == SESS_EDIT) {
            QRectF card = sessCardRect(400, 216, s);
            fillRound(g, card, 16 * s, pal.surface);
            strokeRound(g, card, 16 * s, pal.border);
            qreal hx = card.x() + 24 * s;
            textIn(g, m_editIdx < 0 ? T("New session", "Nova sessão")
                                    : T("Rename session", "Renomear sessão"),
                   titleFont(16 * s), pal.text,
                   QRectF(hx, card.y() + 16 * s, card.width() - 48 * s,
                          30 * s), Qt::AlignLeft);
            QRectF input(hx, card.y() + 58 * s, card.width() - 48 * s, 46 * s);
            fillRound(g, input, 10 * s, pal.bg);
            strokeRound(g, input, 10 * s,
                        m_editError ? pal.red : pal.text, 1.4);
            bool empty = m_editText.isEmpty() && m_editPreedit.isEmpty();
            QString shown = empty
                ? T("Session name, e.g. Mathematics",
                    "Nome da sessão, ex.: Matemática")
                : m_editText.left(m_editCaret) + m_editPreedit +
                      m_editText.mid(m_editCaret);
            QFontMetricsF fm(fRow);
            qreal textX = input.x() + 14 * s;
            qreal avail = input.width() - 28 * s;
            int shownCaret = m_editCaret + m_editPreedit.size();
            qreal caretW = empty ? 0 : fm.horizontalAdvance(shown.left(shownCaret));
            qreal offset = 0;
            if (caretW > avail - 4 * s) offset = caretW - avail + 4 * s;
            g.save();
            g.setClipRect(input.adjusted(6 * s, 2 * s, -6 * s, -2 * s));
            if (!empty && m_editAnchor != m_editCaret) {
                int a = std::min(m_editAnchor, m_editCaret);
                int b = std::max(m_editAnchor, m_editCaret);
                qreal x1 = textX - offset + fm.horizontalAdvance(m_editText.left(a));
                qreal x2 = textX - offset + fm.horizontalAdvance(m_editText.left(b));
                QColor sel = pal.green;
                sel.setAlpha(m_dark ? 90 : 70);
                g.fillRect(QRectF(x1, input.y() + 8 * s, x2 - x1,
                                  input.height() - 16 * s), sel);
            }
            textIn(g, shown, fRow,
                   empty ? pal.tertiary : pal.text,
                   QRectF(textX - offset, input.y(),
                          avail + offset + 200 * s, input.height()),
                   Qt::AlignLeft);
            if (!m_editPreedit.isEmpty()) {
                qreal x1 = textX - offset +
                           fm.horizontalAdvance(m_editText.left(m_editCaret));
                qreal x2 = x1 + fm.horizontalAdvance(m_editPreedit);
                g.setPen(QPen(pal.green, 1.4 * s));
                g.drawLine(QPointF(x1, input.bottom() - 9 * s),
                           QPointF(x2, input.bottom() - 9 * s));
            }
            if (m_editBlink) {
                qreal cx = textX - offset + caretW;
                g.setPen(QPen(pal.text, 1.6 * s));
                g.drawLine(QPointF(cx + 1 * s, input.center().y() - 11 * s),
                           QPointF(cx + 1 * s, input.center().y() + 11 * s));
            }
            g.restore();
            if (m_editError)
                textIn(g, m_editErrorText, fSmall, pal.red,
                       QRectF(hx, card.y() + 110 * s, card.width() - 48 * s,
                              18 * s), Qt::AlignLeft);
            qreal bw = (card.width() - 48 * s - 10 * s) / 2;
            qreal y = card.bottom() - 24 * s - 42 * s;
            drawSessButton(g, QRectF(hx, y, bw, 42 * s), T("Cancel", "Cancelar"),
                           false, m_sessHoverKind == 10, pal, s, fBtn);
            drawSessButton(g, QRectF(hx + bw + 10 * s, y, bw, 42 * s),
                           m_editIdx < 0 ? T("Create", "Criar")
                                         : T("Save", "Salvar"),
                           true, m_sessHoverKind == 6, pal, s, fBtn);
            return;
        }
        if (m_sessUi == SESS_DELETE) {
            QRectF card = sessCardRect(400, 196, s);
            fillRound(g, card, 16 * s, pal.surface);
            strokeRound(g, card, 16 * s, pal.border);
            qreal hx = card.x() + 24 * s;
            textIn(g, T("Delete session?", "Excluir sessão?"),
                   titleFont(16 * s), pal.text,
                   QRectF(hx, card.y() + 16 * s, card.width() - 48 * s,
                          30 * s), Qt::AlignLeft);
            QString name = m_deleteIdx >= 0 &&
                                   m_deleteIdx < int(m_sessions.size())
                               ? m_sessions[m_deleteIdx].name : QString();
            textIn(g, T("“%1” and its recorded time will be removed.",
                        "“%1” e o tempo registrado dela serão removidos.")
                          .arg(name),
                   fRow, pal.secondary,
                   QRectF(hx, card.y() + 56 * s, card.width() - 48 * s,
                          44 * s), Qt::AlignLeft);
            qreal bw = (card.width() - 48 * s - 10 * s) / 2;
            qreal y = card.bottom() - 24 * s - 42 * s;
            drawSessButton(g, QRectF(hx, y, bw, 42 * s), T("Cancel", "Cancelar"),
                           false, m_sessHoverKind == 10, pal, s, fBtn);
            QRectF delBtn(hx + bw + 10 * s, y, bw, 42 * s);
            fillRound(g, delBtn, 10 * s, pal.red);
            textIn(g, T("Delete session", "Excluir"), fBtn, QColor(255, 255, 255),
                   delBtn);
            return;
        }
        if (m_sessUi == SESS_INFO) {
            QRectF card = sessInfoCardRect(s);
            qreal hs = std::min(s, qreal(1.25));
            fillRound(g, card, 16 * hs, pal.surface);
            strokeRound(g, card, 16 * hs, pal.border);
            qreal pad = 34 * hs;
            qreal hx = card.x() + pad, hw = card.width() - pad * 2;
            textIn(g, T("What are sessions?", "Para que servem as sessões?"),
                   titleFont(21 * hs), pal.text,
                   QRectF(hx, card.y() + 22 * hs, hw - 50 * hs, 34 * hs),
                   Qt::AlignLeft);
            QRectF closeBtn(card.right() - 52 * hs, card.y() + 18 * hs,
                            34 * hs, 30 * hs);
            if (m_sessHoverKind == 12)
                fillRound(g, closeBtn, 7 * hs, pal.hoverBg);
            QPointF c = closeBtn.center();
            g.setPen(QPen(pal.secondary, 1.6 * hs, Qt::SolidLine, Qt::RoundCap));
            g.drawLine(c + QPointF(-5, -5) * hs, c + QPointF(5, 5) * hs);
            g.drawLine(c + QPointF(5, -5) * hs, c + QPointF(-5, 5) * hs);
            g.setPen(QPen(pal.border, 1));
            g.drawLine(QPointF(hx, card.y() + 70 * hs),
                       QPointF(hx + hw, card.y() + 70 * hs));
            qreal contentH = sessInfoContentH(card.width(), s);
            qreal maxScroll = std::max(qreal(0), contentH - card.height());
            m_infoScroll = std::clamp(m_infoScroll, qreal(0), maxScroll);
            qreal y = card.y() + 86 * hs - m_infoScroll;
            g.save();
            g.setClipRect(QRectF(card.x() + 4 * hs, card.y() + 78 * hs,
                                 card.width() - 8 * hs,
                                 card.height() - 90 * hs));
            QFont fBody = font(13.5 * hs, false);
            for (const QString& text : sessInfoBullets()) {
                g.setPen(Qt::NoPen); g.setBrush(pal.green);
                g.drawEllipse(QPointF(hx + 3 * hs, y + 8 * hs), 2.2 * hs,
                              2.2 * hs);
                QRectF r(hx + 18 * hs, y, hw - 18 * hs, 10000 * hs);
                QRectF used = QFontMetricsF(fBody, g.device()).boundingRect(
                    r, Qt::AlignLeft | Qt::TextWordWrap, text);
                g.setFont(fBody); g.setPen(pal.secondary);
                g.drawText(r, Qt::AlignLeft | Qt::TextWordWrap, text);
                y += used.height() + 14 * hs;
            }
            g.restore();
            drawInfoScrollbar(g, card, s, pal, contentH, m_infoScroll);
            return;
        }
        (void)fSmallSemi;
    }

    void sessHit(const Layout& L, qreal s, const QPointF& p, int& kind,
                 int& idx) const {
        kind = 0; idx = -2;
        if (m_sessUi == SESS_DROPDOWN) {
            if (L.sessionPill.contains(p)) { kind = 1; return; }
            if (L.sessionInfoBtn.contains(p)) { kind = 8; return; }
            QRectF panel = sessPanelRect(L, s);
            if (!panel.contains(p)) return;
            int total = sessListCount() + 1;
            for (int row = 0; row < total; ++row) {
                QRectF r = sessRowRect(panel, row, s);
                if (!r.contains(p)) continue;
                if (row == total - 1) { kind = 5; return; }
                idx = row - 1;
                if (idx >= 0 && p.x() > r.right() - 60 * s) {
                    kind = p.x() > r.right() - 32 * s ? 4 : 3;
                    return;
                }
                kind = 2;
                return;
            }
            return;
        }
        if (m_sessUi == SESS_RANKING) {
            qreal cs = sessRankingScale(s);
            QRectF card = sessRankingCard(s);
            if (m_periodMenu) {
                for (int i = 0; i < 4; ++i)
                    if (rankingPeriodOptionRect(s, i).contains(p)) {
                        kind = 17; idx = i; return;
                    }
            }
            if (m_exportMenu && rankingExportOptionRect(s).contains(p))
                kind = 15;
            else if (sessRankingCloseRect(card, cs).contains(p))
                kind = 13;
            else if (sessRankingPeriodRect(card, s, cs).contains(p))
                kind = 16;
            else if (!m_sessions.empty() &&
                     sessRankingExportRect(card, s, cs).contains(p))
                kind = 14;
            return;
        }
        if (m_sessUi == SESS_EDIT || m_sessUi == SESS_DELETE) {
            QRectF card = sessCardRect(400, m_sessUi == SESS_EDIT ? 216 : 196, s);
            qreal hx = card.x() + 24 * s;
            qreal bw = (card.width() - 48 * s - 10 * s) / 2;
            qreal y = card.bottom() - 24 * s - 42 * s;
            if (QRectF(hx, y, bw, 42 * s).contains(p)) { kind = 10; return; }
            if (QRectF(hx + bw + 10 * s, y, bw, 42 * s).contains(p)) {
                kind = m_sessUi == SESS_EDIT ? 6 : 11;
                return;
            }
            return;
        }
        if (m_sessUi == SESS_INFO) {
            QRectF card = sessInfoCardRect(s);
            qreal hs = std::min(s, qreal(1.25));
            if (QRectF(card.right() - 52 * hs, card.y() + 18 * hs, 34 * hs,
                       30 * hs).contains(p)) kind = 12;
            return;
        }
    }
    QRectF editInputRect(qreal s) const {
        QRectF card = sessCardRect(400, 216, s);
        return QRectF(card.x() + 24 * s, card.y() + 58 * s,
                      card.width() - 48 * s, 46 * s);
    }
    int editSelStart() const {
        return std::min(m_editAnchor, m_editCaret);
    }
    int editSelEnd() const {
        return std::max(m_editAnchor, m_editCaret);
    }
    void editBlinkReset() {
        m_editBlink = true;
        if (m_editBlinkTimer) m_editBlinkTimer->start();
    }
    void editSetCaret(int pos, bool extend) {
        m_editCaret = std::clamp(pos, 0, int(m_editText.size()));
        if (!extend) m_editAnchor = m_editCaret;
        editBlinkReset();
        update();
    }
    bool editDeleteSelection() {
        if (m_editAnchor == m_editCaret) return false;
        int a = editSelStart(), b = editSelEnd();
        m_editText.remove(a, b - a);
        m_editCaret = m_editAnchor = a;
        return true;
    }
    void editInsert(const QString& raw) {
        QString clean;
        for (QChar c : raw)
            if (c.isPrint()) clean += c;
        if (clean.isEmpty()) return;
        editDeleteSelection();
        int room = 40 - int(m_editText.size());
        if (room <= 0) return;
        clean = clean.left(room);
        m_editText.insert(m_editCaret, clean);
        m_editCaret += clean.size();
        m_editAnchor = m_editCaret;
        m_editError = false;
        editBlinkReset();
        update();
    }
    int editPosAt(QPointF p) {
        qreal s = scale();
        QRectF input = editInputRect(s);
        QFont f = font(13.5 * s, false);
        QFontMetricsF fm(f);
        qreal textX = input.x() + 14 * s;
        qreal avail = input.width() - 28 * s;
        qreal caretW = fm.horizontalAdvance(m_editText.left(m_editCaret));
        qreal offset = caretW > avail - 4 * s
                           ? caretW - avail + 4 * s : 0;
        qreal x = p.x() - textX + offset;
        int best = 0;
        qreal bestDist = 1e9;
        for (int i = 0; i <= int(m_editText.size()); ++i) {
            qreal w = fm.horizontalAdvance(m_editText.left(i));
            qreal d = std::abs(w - x);
            if (d < bestDist) { bestDist = d; best = i; }
        }
        return best;
    }
    void sessOpenEdit(int idx, int returnUi) {
        m_editIdx = idx;
        m_editText = idx >= 0 ? m_sessions[idx].name : QString();
        m_editCaret = m_editAnchor = int(m_editText.size());
        m_editPreedit.clear();
        m_editError = false;
        m_sessReturnUi = returnUi;
        m_sessUi = SESS_EDIT;
        editBlinkReset();
        setFocus();
        if (QGuiApplication::inputMethod())
            QGuiApplication::inputMethod()->update(Qt::ImQueryAll);
        update();
    }
    void sessConfirmEdit() {
        QString name = m_editText.trimmed();
        if (name.isEmpty()) {
            m_editError = true;
            m_editErrorText = T("Give the session a name.",
                                "Dê um nome para a sessão.");
            update();
            return;
        }
        int dup = sessFind(name);
        if (dup >= 0 && dup != m_editIdx) {
            m_editError = true;
            m_editErrorText = T("A session with this name already exists.",
                                "Já existe uma sessão com esse nome.");
            update();
            return;
        }
        if (m_editIdx >= 0) {
            m_sessions[m_editIdx].name = name;
            saveState();
            m_sessUi = m_sessReturnUi;
        } else {
            Session se; se.name = name;
            m_sessions.push_back(se);
            int newIdx = int(m_sessions.size()) - 1;
            m_sessUi = SESS_NONE;
            selectSession(newIdx);
        }
        update();
    }
    void sessConfirmDelete() {
        if (m_deleteIdx < 0 || m_deleteIdx >= int(m_sessions.size())) {
            m_sessUi = SESS_NONE;
            return;
        }
        sessSync();
        bool wasActive = m_deleteIdx == m_activeSession;
        m_sessions.erase(m_sessions.begin() + m_deleteIdx);
        if (wasActive) m_activeSession = -1;
        else if (m_deleteIdx < m_activeSession) --m_activeSession;
        m_sessLastMs = EpochMs();
        m_sessCounting = sessIsCounting();
        m_sessUi = SESS_NONE;
        saveState();
        update();
    }
    void sessHandleClick(int kind, int idx) {
        switch (m_sessUi) {
            case SESS_DROPDOWN:
                if (kind == 1) { m_sessUi = SESS_NONE; }
                else if (kind == 8) {
                    m_sessReturnUi = SESS_NONE; m_sessUi = SESS_INFO;
                    m_infoScroll = 0;
                }
                else if (kind == 2) { m_sessUi = SESS_NONE; selectSession(idx); }
                else if (kind == 3) sessOpenEdit(idx, SESS_DROPDOWN);
                else if (kind == 4) {
                    m_deleteIdx = idx; m_sessUi = SESS_DELETE;
                } else if (kind == 5) sessOpenEdit(-1, SESS_DROPDOWN);
                else m_sessUi = SESS_NONE;
                break;
            case SESS_EDIT:
                if (kind == 6) sessConfirmEdit();
                else if (kind == 10) m_sessUi = m_sessReturnUi;
                break;
            case SESS_DELETE:
                if (kind == 11) sessConfirmDelete();
                else if (kind == 10) m_sessUi = SESS_DROPDOWN;
                break;
            case SESS_INFO:
                if (kind == 12) m_sessUi = m_sessReturnUi;
                break;
            case SESS_RANKING:
                clearChartTip();
                if (kind == 13) {
                    m_exportMenu = false; m_periodMenu = false;
                    m_sessUi = SESS_NONE;
                } else if (kind == 14) {
                    m_periodMenu = false;
                    m_exportMenu = !m_exportMenu;
                } else if (kind == 15) {
                    m_exportMenu = false;
                    exportSessionsCsv();
                } else if (kind == 16) {
                    m_exportMenu = false;
                    m_periodMenu = !m_periodMenu;
                } else if (kind == 17) {
                    m_periodMenu = false;
                    m_chartPeriod = std::clamp(idx, 0, 3);
                    saveState();
                } else if (m_exportMenu || m_periodMenu) {
                    m_exportMenu = false;
                    m_periodMenu = false;
                }
                break;
            default: break;
        }
        update();
    }

    qint64 pomoPhaseDurationMs() const {
        int minutes = m_pomoPhase == PHASE_FOCUS ? m_pomoFocusMin
                      : m_pomoPhase == PHASE_BREAK ? m_pomoBreakMin : 15;
        return qint64(minutes) * 60 * 1000;
    }
    qint64 pomoRemainingMs() const {
        if (!m_pomoRunning) return std::max<qint64>(0, m_pomoRemainingMs);
        qint64 used = std::chrono::duration_cast<std::chrono::milliseconds>(
                          Clock::now() - m_pomoSteadyStart).count();
        return std::max<qint64>(0, m_pomoRemainingMs - used);
    }
    void pomoAdvancePhase() {
        if (m_pomoPhase == PHASE_FOCUS)
            m_pomoPhase = m_pomoCycle >= 4 ? PHASE_LONG_BREAK : PHASE_BREAK;
        else if (m_pomoPhase == PHASE_BREAK) {
            m_pomoCycle = std::min(4, m_pomoCycle + 1);
            m_pomoPhase = PHASE_FOCUS;
        } else {
            m_pomoCycle = 1;
            m_pomoPhase = PHASE_FOCUS;
        }
        m_pomoRemainingMs = pomoPhaseDurationMs();
    }
    void pomoPhaseEnded() {
        sessSync();
        pomoAdvancePhase();
        m_pomoSteadyStart = Clock::now();
        m_pomoRunning = true;
        if (m_alarmOn) startAlarmSoundCount(2);
        if (isMinimized())
            setWindowState(windowState() & ~Qt::WindowMinimized);
        raise();
        refreshTimer();
        saveState();
        update();
    }
    void pomoSkip() {
        sessSync();
        stopAlarmSound();
        bool wasRunning = m_pomoRunning;
        pomoAdvancePhase();
        m_pomoRunning = wasRunning;
        if (wasRunning) m_pomoSteadyStart = Clock::now();
        refreshTimer();
        saveState();
        update();
    }
    void pomoSetMinutes(int field, int minutes) {
        minutes = std::clamp(minutes, 1, 99);
        int& target = field == 0 ? m_pomoFocusMin : m_pomoBreakMin;
        bool atFull = !m_pomoRunning &&
                      m_pomoRemainingMs == pomoPhaseDurationMs() &&
                      ((field == 0 && m_pomoPhase == PHASE_FOCUS) ||
                       (field == 1 && m_pomoPhase == PHASE_BREAK));
        target = minutes;
        if (atFull) m_pomoRemainingMs = pomoPhaseDurationMs();
        saveState();
        update();
    }
    void pomoAdjustField(int delta) {
        if (m_pomoRunning) return;
        int current = m_pomoSelectedField == 0 ? m_pomoFocusMin : m_pomoBreakMin;
        int next = (current - 1 + delta) % 99;
        if (next < 0) next += 99;
        m_pomoFieldFresh = true;
        pomoSetMinutes(m_pomoSelectedField, next + 1);
    }
    void pomoTypeDigit(int digit) {
        if (m_pomoRunning) return;
        int current = m_pomoSelectedField == 0 ? m_pomoFocusMin : m_pomoBreakMin;
        if (m_pomoFieldFresh) {
            pomoSetMinutes(m_pomoSelectedField, std::max(1, digit));
            m_pomoFieldFresh = false;
        } else {
            pomoSetMinutes(m_pomoSelectedField,
                           std::min(99, current * 10 + digit));
            if (m_pomoSelectedField < 1) m_pomoSelectedField++;
            m_pomoFieldFresh = true;
        }
    }

    qint64 elapsedMs() const {
        qint64 total = m_accumMs;
        if (m_running)
            total += std::chrono::duration_cast<std::chrono::milliseconds>(
                         Clock::now() - m_steadyStart).count();
        return std::max<qint64>(0, total);
    }
    qint64 timerRemainingMs() const {
        if (!m_timerRunning) return std::max<qint64>(0, m_timerRemainingMs);
        qint64 used = std::chrono::duration_cast<std::chrono::milliseconds>(
                          Clock::now() - m_timerSteadyStart).count();
        return std::max<qint64>(0, m_timerRemainingMs - used);
    }
    static QString stateDir() {
        QString base = QStandardPaths::writableLocation(
            QStandardPaths::GenericConfigLocation);
        if (base.isEmpty()) base = QDir::homePath() + "/.config";
        QString dir = base + "/study-timer";
        QDir().mkpath(dir);
        return dir;
    }
    void saveState() {
        if (m_demo) return;
        if (m_mini) {
            m_miniPos = pos();
            m_hasMiniPos = true;
        }
        sessSync();
        m_lastSaveMs = EpochMs();
        QSaveFile f(stateDir() + "/state.txt");
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return;
        QString out;
        out += QString("dark=%1\n").arg(m_dark ? 1 : 0);
        out += QString("lang=%1\n").arg(langPersistCode(m_lang));
        out += QStringLiteral("top=0\n");
        out += QString("running=%1\n").arg(m_running ? 1 : 0);
        out += QString("elapsed=%1\n").arg(elapsedMs());
        out += QString("savedAt=%1\n").arg(EpochMs());
        QSize sz = m_mini ? m_preMiniGeometry.size()
                   : isFullScreen() ? m_preFullSize
                                    : normalGeometry().size();
        if (!sz.isValid() || sz.isEmpty()) sz = m_savedSize;
        out += QString("win=%1,%2\n").arg(sz.width()).arg(sz.height());
        if (m_hasMiniPos) {
            out += QString("miniX=%1\n").arg(m_miniPos.x());
            out += QString("miniY=%1\n").arg(m_miniPos.y());
        }
        out += QString("mode=%1\n").arg(m_mode);
        out += QString("timerDuration=%1\n").arg(m_timerDurationMs);
        out += QString("timerRemaining=%1\n").arg(timerRemainingMs());
        out += QString("timerRunning=%1\n").arg(m_timerRunning ? 1 : 0);
        out += QString("timerFinished=%1\n").arg(m_timerFinished ? 1 : 0);
        out += QString("alarmOn=%1\n").arg(m_alarmOn ? 1 : 0);
        out += QString("alarmSound=%1\n").arg(m_alarmSound);
        out += "alarmCustomFile=" + m_alarmCustomFile + "\n";
        out += "alarmCustomName=" + sessEncode(m_alarmCustomName) + "\n";
        out += QString("pomoFocus=%1\n").arg(m_pomoFocusMin);
        out += QString("pomoBreak=%1\n").arg(m_pomoBreakMin);
        out += QString("pomoPhase=%1\n").arg(m_pomoPhase);
        out += QString("pomoCycle=%1\n").arg(m_pomoCycle);
        out += QString("pomoRemaining=%1\n").arg(pomoRemainingMs());
        out += QString("pomoRunning=%1\n").arg(m_pomoRunning ? 1 : 0);
        out += QString("sessionAsk=%1\n").arg(m_sessionAsk ? 1 : 0);
        out += QString("chartPeriod=%1\n").arg(m_chartPeriod);
        out += "sessionActive=" +
               (m_activeSession >= 0
                    ? sessEncode(m_sessions[m_activeSession].name)
                    : QString()) + "\n";
        for (const Session& se : m_sessions) {

            out += "session=" + sessEncode(se.name) + "|" +
                   QString::number(se.totalMs) + "|" +
                   QString::number(se.starts) + "|";
            bool first = true;
            for (auto it = se.days.constBegin(); it != se.days.constEnd();
                 ++it) {
                if (!first) out += ",";
                first = false;
                out += it.key() + ":" + QString::number(it.value());
            }
            out += "\n";
        }
        out += "laps=";
        for (size_t i = 0; i < m_laps.size(); ++i) {
            if (i) out += ",";
            out += QString::number(m_laps[i]);
        }
        out += "\n";

        out += "lapSessions=";
        for (size_t i = 0; i < m_laps.size(); ++i) {
            if (i) out += ",";
            if (i < m_lapSessions.size()) {
                const QString& v = m_lapSessions[i];
                out += v == QStringLiteral("*") ? v : sessEncode(v);
            }
        }
        out += "\n";
        f.write(out.toUtf8());
        f.commit();
    }
    void loadState() {
        QFile f(stateDir() + "/state.txt");
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            m_sessLastMs = EpochMs();
            return;
        }
        qint64 elapsed = 0, savedAt = 0;
        bool wasRunning = false, timerWasRunning = false, pomoWasRunning = false;
        QString activeName;
        while (!f.atEnd()) {
            QString line = QString::fromUtf8(f.readLine()).trimmed();
            int eq = line.indexOf('=');
            if (eq < 0) continue;
            QString key = line.left(eq), val = line.mid(eq + 1);
            if (key == "dark") m_dark = val.toInt() != 0;
            else if (key == "lang") {
                int lang = langFromPersistCode(val);
                if (lang >= 0) m_lang = lang;
            }
            else if (key == "top") {   }
            else if (key == "miniX") {
                m_miniPos.setX(val.toInt());
                m_hasMiniPos = true;
            }
            else if (key == "miniY") {
                m_miniPos.setY(val.toInt());
                m_hasMiniPos = true;
            }
            else if (key == "running") wasRunning = val.toInt() != 0;
            else if (key == "elapsed") elapsed = val.toLongLong();
            else if (key == "savedAt") savedAt = val.toLongLong();
            else if (key == "mode")
                m_mode = val.toInt() == 1 ? MODE_TIMER
                         : val.toInt() == 2 ? MODE_POMODORO : MODE_STOPWATCH;
            else if (key == "pomoFocus") m_pomoFocusMin = std::clamp(val.toInt(), 1, 99);
            else if (key == "pomoBreak") m_pomoBreakMin = std::clamp(val.toInt(), 1, 99);
            else if (key == "pomoPhase") m_pomoPhase = std::clamp(val.toInt(), 0, 2);
            else if (key == "pomoCycle") m_pomoCycle = std::clamp(val.toInt(), 1, 4);
            else if (key == "pomoRemaining") m_pomoRemainingMs = val.toLongLong();
            else if (key == "pomoRunning") pomoWasRunning = val.toInt() != 0;
            else if (key == "timerDuration") m_timerDurationMs = val.toLongLong();
            else if (key == "timerRemaining") m_timerRemainingMs = val.toLongLong();
            else if (key == "timerRunning") timerWasRunning = val.toInt() != 0;
            else if (key == "timerFinished") m_timerFinished = val.toInt() != 0;
            else if (key == "alarmOn") m_alarmOn = val.toInt() != 0;
            else if (key == "alarmSound")
                m_alarmSound = std::clamp(val.toInt(), 0, 4);
            else if (key == "alarmCustomFile")
                m_alarmCustomFile = QFileInfo(val).fileName();
            else if (key == "alarmCustomName")
                m_alarmCustomName = sessDecode(val);
            else if (key == "sessionAsk") m_sessionAsk = val.toInt() != 0;
            else if (key == "chartPeriod")
                m_chartPeriod = std::clamp(val.toInt(), 0, 3);
            else if (key == "sessionActive") activeName = sessDecode(val);
            else if (key == "session") {
                Session se;
                if (sessParseLine(val, se)) m_sessions.push_back(se);
            }
            else if (key == "laps" && !val.isEmpty()) {
                for (const QString& item : val.split(','))
                    if (!item.isEmpty()) m_laps.push_back(item.toLongLong());
            }
            else if (key == "lapSessions") {
                m_lapSessions.clear();
                for (const QString& item : val.split(','))
                    m_lapSessions.push_back(
                        item == QStringLiteral("*") ? item
                                                    : sessDecode(item));
            } else if (key == "win") {
                QStringList p = val.split(',');
                if (p.size() == 2) {
                    int w = std::max(p[0].toInt(), 420);
                    int h = std::max(p[1].toInt(), 640);
                    m_savedSize = QSize(w, h);
                    m_hasSavedSize = true;
                }
            }
        }
        m_activeSession = activeName.isEmpty() ? -1 : sessFind(activeName);

        qint64 timerRemainSave = m_timerRemainingMs;
        int pomoPhaseSave = m_pomoPhase, pomoCycleSave = m_pomoCycle;
        qint64 pomoRemainSave = m_pomoRemainingMs;
        if (wasRunning && savedAt > 0) {
            qint64 extra = EpochMs() - savedAt;
            if (extra > 0) elapsed += extra;
            m_running = true;
            m_steadyStart = Clock::now();
        }
        m_accumMs = std::max<qint64>(0, elapsed);
        m_timerDurationMs = std::max<qint64>(0, m_timerDurationMs);
        if (timerWasRunning && savedAt > 0) {
            qint64 extra = EpochMs() - savedAt;
            if (extra > 0) m_timerRemainingMs -= extra;
            if (m_timerRemainingMs <= 0) {
                m_timerRemainingMs = 0;
                m_timerFinished = true;
                m_timerExpiredWhileClosed = true;
                m_mode = MODE_TIMER;
            } else {
                m_timerRunning = true;
                m_timerSteadyStart = Clock::now();
            }
        }
        m_timerRemainingMs = std::max<qint64>(0, m_timerRemainingMs);
        m_pomoRemainingMs = std::clamp(m_pomoRemainingMs, qint64(0),
                                       pomoPhaseDurationMs());
        if (pomoWasRunning && savedAt > 0) {
            qint64 extra = std::max<qint64>(0, EpochMs() - savedAt);
            m_pomoRunning = true;

            for (int guard = 0; guard < 10000 && extra >= m_pomoRemainingMs;
                 ++guard) {
                extra -= m_pomoRemainingMs;
                pomoAdvancePhase();
                if (extra == 0) {
                    m_pomoRunning = false;
                    break;
                }
            }
            if (m_pomoRunning) {
                m_pomoRemainingMs -= extra;
                m_pomoSteadyStart = Clock::now();
            }
        }

        if (savedAt > 0 && m_activeSession >= 0) {
            qint64 extra = EpochMs() - savedAt;
            if (extra > 0) {
                std::vector<std::pair<qint64, qint64>> iv;
                if (wasRunning) iv.push_back({0, extra});
                if (timerWasRunning)
                    iv.push_back({0, std::min(extra, timerRemainSave)});
                if (pomoWasRunning) {
                    int phase = pomoPhaseSave, cycle = pomoCycleSave;
                    qint64 remain = pomoRemainSave, t = 0;
                    auto durOf = [&](int ph) {
                        int mins = ph == PHASE_FOCUS ? m_pomoFocusMin
                                   : ph == PHASE_BREAK ? m_pomoBreakMin : 15;
                        return qint64(mins) * 60 * 1000;
                    };
                    for (int guard = 0; guard < 10000 && t < extra; ++guard) {
                        qint64 seg = std::min(remain, extra - t);
                        if (phase == PHASE_FOCUS && seg > 0)
                            iv.push_back({t, t + seg});
                        t += seg;
                        if (seg < remain) break;
                        if (phase == PHASE_FOCUS)
                            phase = cycle >= 4 ? PHASE_LONG_BREAK : PHASE_BREAK;
                        else if (phase == PHASE_BREAK) {
                            cycle = std::min(4, cycle + 1);
                            phase = PHASE_FOCUS;
                        } else {
                            cycle = 1;
                            phase = PHASE_FOCUS;
                        }
                        remain = durOf(phase);
                    }
                }
                std::sort(iv.begin(), iv.end());
                qint64 curA = -1, curB = -1;
                for (auto& seg : iv) {
                    if (curA < 0) { curA = seg.first; curB = seg.second; }
                    else if (seg.first <= curB)
                        curB = std::max(curB, seg.second);
                    else {
                        sessCreditInterval(savedAt + curA, savedAt + curB,
                                           m_activeSession);
                        curA = seg.first; curB = seg.second;
                    }
                }
                if (curA >= 0)
                    sessCreditInterval(savedAt + curA, savedAt + curB,
                                       m_activeSession);
            }
        }
        m_sessLastMs = EpochMs();
        m_sessCounting = sessIsCounting();
        setWindowFlag(Qt::WindowStaysOnTopHint, false);
    }

    void ensurePlayer() {
        if (!m_effectWatchdog) {
            m_effectWatchdog = new QTimer(this);
            m_effectWatchdog->setSingleShot(true);
            connect(m_effectWatchdog, &QTimer::timeout, this, [this] {
                if (!m_playActive) return;
                if (m_playStage == 1 && m_player &&
                    m_player->playbackState() !=
                        QMediaPlayer::PlayingState)
                    onPlaybackError();
                else if (m_playStage == 0 && m_effect &&
                         !m_effect->isPlaying()) {
                    m_effectPending = false;
                    m_playActive = false;
                    m_playPreview = false;
                    m_playLoop = false;
                    m_playStage = 2;
                }
            });
        }
        if (!m_effect) {
            m_effect = new QSoundEffect(this);
            m_effect->setVolume(0.85);
            connect(m_effect, &QSoundEffect::statusChanged, this, [this] {
                if (!m_playActive || m_playStage != 0) return;
                if (m_effect->status() == QSoundEffect::Error) {
                    m_effectPending = false;
                    m_playActive = false;
                    m_playPreview = false;
                    m_playLoop = false;
                    m_playStage = 2;
                } else if (m_effectPending &&
                           m_effect->status() == QSoundEffect::Ready) {
                    m_effectPending = false;
                    m_effect->play();
                }
            });
            connect(m_effect, &QSoundEffect::playingChanged, this, [this] {
                if (m_effect->isPlaying()) {
                    m_effectStarted = true;
                    if (m_effectWatchdog) m_effectWatchdog->stop();
                } else if (m_effectStarted && m_playActive &&
                           m_playStage == 0 && !m_effectPending) {
                    m_effectStarted = false;
                    m_playActive = false;
                    m_playPreview = false;
                    m_playLoop = false;
                    m_playStage = 2;
                }
            });
        }
        QAudioDevice device = QMediaDevices::defaultAudioOutput();
        if (!device.isNull()) m_effect->setAudioDevice(device);
        if (m_player) {
            if (!device.isNull() && m_audioOut)
                m_audioOut->setDevice(device);
            return;
        }
        m_player = new QMediaPlayer(this);
        m_audioOut = new QAudioOutput(this);
        m_audioOut->setVolume(0.9);
        if (!device.isNull()) m_audioOut->setDevice(device);
        m_player->setAudioOutput(m_audioOut);
        connect(m_player, &QMediaPlayer::mediaStatusChanged, this,
                [this](QMediaPlayer::MediaStatus status) {
                    if (status == QMediaPlayer::EndOfMedia)
                        onPlaybackEnded();
                    else if (status == QMediaPlayer::InvalidMedia)
                        onPlaybackError();
                });
        connect(m_player, &QMediaPlayer::playbackStateChanged, this,
                [this](QMediaPlayer::PlaybackState state) {
                    if (state == QMediaPlayer::PlayingState &&
                        m_effectWatchdog)
                        m_effectWatchdog->stop();
                });
        connect(m_player, &QMediaPlayer::errorOccurred, this,
                [this](QMediaPlayer::Error, const QString&) {
                    onPlaybackError();
                });
    }
    void fallbackToEffect() {
        if (!m_playActive || m_playStage != 1 || m_playPath.isEmpty() ||
            m_playTriedEffect)
            return;
        m_playTriedEffect = true;
        m_playCustom = false;
        if (m_player) m_player->stop();
        m_playStage = 0;
        m_effectPending = false;
        m_effectStarted = false;
        m_effect->stop();
        m_effect->setLoopCount(m_playLoop ? QSoundEffect::Infinite
                                          : m_playTimes);
        m_effect->setSource(QUrl::fromLocalFile(m_playPath));
        if (m_effect->status() == QSoundEffect::Ready) {
            m_effect->play();
        } else if (m_effect->status() == QSoundEffect::Error) {
            m_playActive = false;
            m_playPreview = false;
            m_playLoop = false;
            m_playStage = 2;
            return;
        } else {
            m_effectPending = true;
        }
        if (m_effectWatchdog) m_effectWatchdog->start(700);
    }
    QString builtinSoundPath(int soundId) {
        QString cache = QStandardPaths::writableLocation(
            QStandardPaths::CacheLocation);
        QDir().mkpath(cache);
        QString path = cache + QString("/alarm-v2-%1.wav").arg(soundId);
        QByteArray wav = BuildAlarmWav(soundId);
        QFileInfo fi(path);
        if (!fi.exists() || fi.size() != wav.size()) {
            QFile f(path);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                f.write(wav);
                f.close();
            }
        }
        return path;
    }

    void playSound(int soundId, int times, bool loop, bool preview) {
        ensurePlayer();
        if (m_effectWatchdog) m_effectWatchdog->stop();
        m_effectPending = false;
        m_effectStarted = false;
        m_playActive = false;
        m_effect->stop();
        m_player->stop();
        m_playLoop = loop;
        m_playTimes = std::max(1, times);
        m_playLeft = loop ? 0 : m_playTimes;
        m_playPreview = preview;
        m_playCustom = soundId == 4;
        m_playFellBack = false;
        m_playTriedEffect = false;
        m_playStage = 1;
        QString path;
        if (soundId == 4 && customAvailable()) {
            path = stateDir() + "/" + m_alarmCustomFile;
        } else {
            if (soundId == 4) {
                m_soundNote = soundNoteTextForMissing();
                m_playCustom = false;
                m_playFellBack = true;
                m_playStage = 1;
            }
            path = builtinSoundPath(std::clamp(soundId, 0, 3));
        }
        m_playPath = path;
        m_playActive = true;
        if (QMediaDevices::audioOutputs().isEmpty()) {
            if (m_playCustom) {
                m_playCustom = false;
                m_playFellBack = true;
                m_playPath = builtinSoundPath(0);
            }
            fallbackToEffect();
        } else {
            m_player->setSource(QUrl::fromLocalFile(m_playPath));
            m_player->play();
            if (m_effectWatchdog) m_effectWatchdog->start(1200);
        }
        if (loop) m_alarmLimit->start(5 * 60 * 1000);
        else m_alarmLimit->stop();
    }
    QString soundNoteTextForMissing() const {
        return T("Custom file not found — using Classic.",
                 "Arquivo personalizado não encontrado — usando o Clássico.");
    }
    void onPlaybackEnded() {
        if (!m_playActive || m_playStage != 1) return;
        if (m_playLoop) {
            m_player->setPosition(0);
            m_player->play();
            return;
        }
        if (--m_playLeft > 0) {
            m_player->setPosition(0);
            m_player->play();
            return;
        }
        m_playActive = false;
        m_playPreview = false;
        m_playStage = 2;
    }
    void onPlaybackError() {
        if (!m_playActive || m_playStage != 1) return;
        if (!m_playCustom) {
            if (!m_playTriedEffect) {
                fallbackToEffect();
                return;
            }
            m_playActive = false;
            m_playPreview = false;
            m_playLoop = false;
            m_playStage = 2;
            return;
        }

        bool loop = m_playLoop, preview = m_playPreview;
        int left = m_playLeft;
        m_soundNote = T("That file could not be played — using Classic.",
                        "Não foi possível tocar esse arquivo — usando o Clássico.");
        playSound(0, left, loop, preview);
        m_playFellBack = true;
        if (m_soundOpen) update();
    }
    void startAlarmSound(bool loop) {
        playSound(m_alarmSound, 1, loop, false);
    }
    void startAlarmSoundCount(int times) {
        playSound(m_alarmSound, times, false, false);
    }
    void stopAlarmSound() {
        m_effectPending = false;
        m_effectStarted = false;
        m_playActive = false;
        m_playStage = 2;
        if (m_effectWatchdog) m_effectWatchdog->stop();
        if (m_effect) m_effect->stop();
        if (m_player) m_player->stop();
        m_playPreview = false;
        m_playLoop = false;
        m_playLeft = 0;
        if (m_alarmLimit) m_alarmLimit->stop();
    }
    void selectSound(int soundId, bool preview) {
        if (soundId == 4 && !customAvailable()) {
            if (m_alarmCustomFile.isEmpty()) { chooseCustomSound(); return; }
            m_alarmSound = 4;
            m_soundNote = soundNoteTextForMissing();
            saveState();
            if (preview) playSound(4, 1, false, true);
            update();
            return;
        }
        m_alarmSound = std::clamp(soundId, 0, 4);
        m_soundNote.clear();
        saveState();
        if (preview) playSound(m_alarmSound, 1, false, true);
        update();
    }
    void chooseCustomSound() {
        QString filter = T("Audio files (*.wav *.mp3 *.ogg *.m4a *.flac);;"
                           "All files (*)",
                           "Arquivos de áudio (*.wav *.mp3 *.ogg *.m4a "
                           "*.flac);;Todos os arquivos (*)");
        QString src = QFileDialog::getOpenFileName(
            this, T("Choose alarm sound", "Escolher som do alarme"),
            QString(), filter);
        if (src.isEmpty()) return;
        QString ext = QFileInfo(src).suffix().toLower();
        if (!QStringList({"wav", "mp3", "ogg", "m4a", "flac"})
                 .contains(ext)) {
            m_soundNote = T("Pick a wav, mp3, ogg, m4a or flac file.",
                            "Escolha um arquivo wav, mp3, ogg, m4a ou flac.");
            update();
            return;
        }
        QString destName = "custom-alarm." + ext;
        QString dest = stateDir() + "/" + destName;
        stopAlarmSound();
        bool copied = QFileInfo(src).absoluteFilePath() ==
                          QFileInfo(dest).absoluteFilePath();
        if (!copied) {
            QFile::remove(dest);
            copied = QFile::copy(src, dest);
        }
        if (!copied) {
            m_soundNote = T("That file could not be copied — using Classic.",
                            "Não foi possível copiar esse arquivo — usando "
                            "o Clássico.");
            update();
            return;
        }

        for (const char* e : {"wav", "mp3", "ogg", "m4a", "flac"}) {
            QString other = stateDir() + "/custom-alarm." + e;
            if (other != dest) QFile::remove(other);
        }
        m_alarmCustomFile = destName;
        m_alarmCustomName = QFileInfo(src).fileName();
        m_alarmSound = 4;
        m_soundNote.clear();
        saveState();
        playSound(4, 1, false, true);
        update();
    }
    void closeSoundModal() {
        m_soundOpen = false;
        if (m_playPreview) stopAlarmSound();
        update();
    }
    void stopAlarm() {
        m_alarmRinging = false;
        stopAlarmSound();
        refreshTimer();
    }
    void finishTimer() {
        sessSync();
        m_timerRunning = false;
        m_timerRemainingMs = 0;
        m_timerFinished = true;
        m_mode = MODE_TIMER;
        if (m_alarmOn) {
            m_alarmRinging = true;
            m_flashPhase = true;
            m_lastFlashMs = EpochMs();
            startAlarmSound(true);
        }
        if (isMinimized())
            setWindowState(windowState() & ~Qt::WindowMinimized);
        raise();
        activateWindow();
        refreshTimer();
        saveState();
        update();
    }

    void refreshTimer() {
        if (m_running || m_timerRunning || m_pomoRunning || m_alarmRinging) {

            m_tick->setInterval(m_alarmRinging ? 250
                                : m_mode == MODE_STOPWATCH && m_running ? 33
                                                                        : 100);
            m_tick->start();
        } else m_tick->stop();
    }
    void onTick() {
        if (m_mini && !m_alarmRinging &&
            !(m_pomoRunning && pomoRemainingMs() <= 0) &&
            !(m_timerRunning && timerRemainingMs() <= 0)) {
            if ((m_running || m_timerRunning || m_pomoRunning) &&
                EpochMs() - m_lastSaveMs > 1000)
                saveState();
            update();
            return;
        }
        if (m_pomoRunning && pomoRemainingMs() <= 0) { pomoPhaseEnded(); return; }
        if (m_timerRunning && timerRemainingMs() <= 0) { finishTimer(); return; }
        if (m_alarmRinging && EpochMs() - m_lastFlashMs > 500) {
            m_lastFlashMs = EpochMs();
            m_flashPhase = !m_flashPhase;
        }
        if ((m_running || m_timerRunning || m_pomoRunning) && EpochMs() - m_lastSaveMs > 1000)
            saveState();
        if ((m_sessUi == SESS_DROPDOWN || m_sessUi == SESS_RANKING) &&
            sessIsCounting() && m_activeSession >= 0 &&
            EpochMs() - m_sessUiTickMs >= 200) {
            m_sessUiTickMs = EpochMs();
            Layout L = computeLayout();
            QRectF area = m_sessUi == SESS_DROPDOWN
                              ? sessPanelRect(L, scale())
                              : sessRankingCard(scale());
            update(area.adjusted(-2, -2, 2, 2).toAlignedRect());
            return;
        }
        if (m_alarmRinging) update();
        else {
            Layout L = computeLayout();
            update(L.ring.adjusted(-6, -6, 6, 6).toAlignedRect());

            if (m_mode == MODE_STOPWATCH && elapsedMs() < 100)
                update(L.resetBtn.adjusted(-4, -4, 4, 4).toAlignedRect());
        }
    }
    qreal transEase() const {
        if (m_transFrom < 0) return 1;
        qreal p = m_transFrozen >= 0
                      ? m_transFrozen
                      : qreal(EpochMs() - m_transStartMs) / 220.0;
        p = std::clamp(p, qreal(0), qreal(1));
        qreal q = 1 - p;
        return 1 - q * q * q;
    }
    void setMode(int mode) {
        m_langMenu = false;
        m_exportMenu = false; m_periodMenu = false;
        m_copyHoverIdx = -1;
        if (mode != m_mode && isVisible() && !isMinimized()) {

            m_transOld = grab();
            int from = m_mode;
            m_mode = mode;
            m_transFrom = -1;
            m_transNew = grab();
            m_transFrom = from;
            m_transFrozen = -1;
            m_transStartMs = EpochMs();
            if (m_transTimer) m_transTimer->start();
        } else {
            m_mode = mode;
        }
        refreshTimer();
        saveState(); update();
    }
    void setDuration(qint64 ms) {
        if (m_timerRunning || m_alarmRinging) return;
        const qint64 maxMs = (99LL * 3600 + 59 * 60 + 59) * 1000;
        m_timerDurationMs = std::clamp(ms, qint64(0), maxMs);
        m_timerRemainingMs = m_timerDurationMs;
        m_timerFinished = false;
        saveState();
        update();
    }
    void durationParts(qint64 parts[3]) const {
        parts[0] = m_timerDurationMs / 3600000;
        parts[1] = (m_timerDurationMs / 60000) % 60;
        parts[2] = (m_timerDurationMs / 1000) % 60;
    }
    void applyParts(qint64 parts[3]) {
        parts[0] = std::clamp<qint64>(parts[0], 0, 99);
        parts[1] = std::clamp<qint64>(parts[1], 0, 59);
        parts[2] = std::clamp<qint64>(parts[2], 0, 59);
        setDuration((parts[0] * 3600 + parts[1] * 60 + parts[2]) * 1000);
    }
    void adjustField(int delta) {
        if (m_timerRunning || m_alarmRinging) return;
        qint64 parts[3];
        durationParts(parts);
        qint64 limit = m_selectedField == 0 ? 100 : 60;
        parts[m_selectedField] = (parts[m_selectedField] + delta) % limit;
        if (parts[m_selectedField] < 0) parts[m_selectedField] += limit;
        m_fieldFresh = true;
        applyParts(parts);
    }
    void typeDigit(int digit) {
        if (m_timerRunning || m_alarmRinging) return;
        qint64 parts[3];
        durationParts(parts);
        if (m_fieldFresh) {
            parts[m_selectedField] = digit;
            m_fieldFresh = false;
        } else {
            parts[m_selectedField] = parts[m_selectedField] * 10 + digit;
            if (m_selectedField > 0 && parts[m_selectedField] > 59)
                parts[m_selectedField] = 59;
            if (m_selectedField < 2) m_selectedField++;
            m_fieldFresh = true;
        }
        applyParts(parts);
    }
    void toggleStartPause() {
        sessSync();
        bool wasRunning = m_mode == MODE_POMODORO ? m_pomoRunning
                          : m_mode == MODE_TIMER ? m_timerRunning
                                                 : m_running;
        if (m_mode == MODE_POMODORO) {
            if (m_pomoRunning) {
                m_pomoRemainingMs = pomoRemainingMs();
                m_pomoRunning = false;
                stopAlarmSound();
            } else {
                if (m_pomoRemainingMs <= 0)
                    m_pomoRemainingMs = pomoPhaseDurationMs();
                m_pomoSteadyStart = Clock::now();
                m_pomoRunning = true;
            }
        } else if (m_mode == MODE_TIMER) {
            if (m_alarmRinging) {
                stopAlarm();
            } else if (m_timerFinished) {
                m_timerFinished = false;
                m_timerRemainingMs = m_timerDurationMs;
                m_timerSteadyStart = Clock::now();
                m_timerRunning = m_timerDurationMs > 0;
            } else if (m_timerRunning) {
                m_timerRemainingMs = timerRemainingMs();
                m_timerRunning = false;
            } else {
                if (m_timerRemainingMs <= 0) m_timerRemainingMs = m_timerDurationMs;
                if (m_timerRemainingMs <= 0) return;
                m_timerSteadyStart = Clock::now();
                m_timerRunning = true;
            }
        } else if (m_running) {
            m_accumMs = elapsedMs();
            m_running = false;
        } else {
            m_steadyStart = Clock::now();
            m_running = true;
        }
        bool nowRunning = m_mode == MODE_POMODORO ? m_pomoRunning
                          : m_mode == MODE_TIMER ? m_timerRunning
                                                 : m_running;
        if (!wasRunning && nowRunning) sessNoteUserStart();
        refreshTimer();
        saveState();
        update();
    }
    void addLap() {

        qint64 now = elapsedMs();
        if (now <= 0) return;

        while (m_lapSessions.size() < m_laps.size())
            m_lapSessions.push_back(QString());
        m_laps.push_back(now);
        m_lapSessions.push_back(
            m_activeSession >= 0 &&
                    m_activeSession < int(m_sessions.size())
                ? m_sessions[m_activeSession].name
                : QStringLiteral("*"));
        m_scrollPx = 0;
        saveState();
        update();
    }
    void restart() {
        sessSync();
        if (m_mode == MODE_POMODORO) {
            stopAlarmSound();
            m_pomoRemainingMs = pomoPhaseDurationMs();
            m_pomoSteadyStart = Clock::now();
            m_pomoRunning = true;
            refreshTimer();
            saveState();
            update();
            return;
        }
        if (m_mode == MODE_TIMER) {
            stopAlarm();
            m_timerFinished = false;
            m_timerRemainingMs = m_timerDurationMs;
            m_timerSteadyStart = Clock::now();
            m_timerRunning = m_timerDurationMs > 0;
        } else {
            m_accumMs = 0;
            m_laps.clear(); m_lapSessions.clear();
            m_scrollPx = 0;
            m_copyHoverIdx = m_copiedIdx = -1;
            m_steadyStart = Clock::now();
            m_running = true;
        }
        refreshTimer();
        saveState();
        update();
    }
    void resetAll() {
        sessSync();
        if (m_mode == MODE_POMODORO) {
            stopAlarmSound();
            m_pomoRunning = false;
            m_pomoPhase = PHASE_FOCUS;
            m_pomoCycle = 1;
            m_pomoRemainingMs = pomoPhaseDurationMs();
            refreshTimer();
            saveState();
            update();
            return;
        }
        if (m_mode == MODE_TIMER) {
            stopAlarm();
            m_timerRunning = false;
            m_timerFinished = false;
            m_timerRemainingMs = m_timerDurationMs;
        } else {
            m_running = false;
            m_accumMs = 0;
            m_laps.clear(); m_lapSessions.clear();
            m_scrollPx = 0;
            m_copyHoverIdx = m_copiedIdx = -1;
        }
        refreshTimer();
        saveState();
        update();
    }
    void copyTime() {
        QGuiApplication::clipboard()->setText(FormatFull(
            m_mode == MODE_TIMER ? timerRemainingMs()
            : m_mode == MODE_POMODORO ? pomoRemainingMs() : elapsedMs()));
    }

    void copyMarker(int i) {
        if (i < 0 || i >= int(m_laps.size())) return;
        qint64 dur = m_laps[i] - (i ? m_laps[i - 1] : 0);
        QGuiApplication::clipboard()->setText(FormatFull(dur));
        m_copiedIdx = i;
        if (m_copiedTimer) m_copiedTimer->start(1200);
        update();
    }
    void exportSessionsCsv() {
        if (m_sessions.empty()) return;
        sessSync();
        static const char* kCsvName[6] = {
            "sessions.csv", "sessoes.csv", "sesiones.csv",
            "sessions.csv", "sitzungen.csv", "sessioni.csv"};
        QString name =
            QString::fromLatin1(kCsvName[std::clamp(m_lang, 0, 5)]);
        QString filter = T("CSV file (*.csv);;All files (*)",
                           "Arquivo CSV (*.csv);;Todos os arquivos (*)");
        QString path = QFileDialog::getSaveFileName(this, QString(), name,
                                                    filter);
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
        f.write("\xEF\xBB\xBF");
        f.write(sessSessionsCsv().toUtf8());
    }
    QString miniCaption() const {
        return QStringLiteral("Study Timer Mini %1")
            .arg(QCoreApplication::applicationPid());
    }
    void kwinRuleSet(bool above) {
        QString configDir = QStandardPaths::writableLocation(
            QStandardPaths::GenericConfigLocation);
        if (configDir.isEmpty()) return;
        QString path = configDir + QStringLiteral("/kwinrulesrc");
        QString content;
        QFile in(path);
        if (in.open(QIODevice::ReadOnly | QIODevice::Text))
            content = QString::fromUtf8(in.readAll());
        const QString id = QStringLiteral("study-timer-mini");
        QStringList lines = content.split(QLatin1Char('\n'));
        QStringList kept;
        bool skipping = false;
        for (const QString& line : lines) {
            QString trimmed = line.trimmed();
            if (trimmed.startsWith(QLatin1Char('[')) &&
                trimmed.endsWith(QLatin1Char(']')))
                skipping = trimmed == QStringLiteral("[") + id +
                                         QStringLiteral("]");
            if (!skipping) kept << line;
        }
        lines = kept;
        auto updateList = [&](const QString& key) {
            for (int i = 0; i < lines.size(); i++) {
                if (!lines[i].trimmed().startsWith(key +
                                                   QStringLiteral("=")))
                    continue;
                QString value = lines[i].section(QLatin1Char('='), 1);
                QStringList parts = value.split(
                    QLatin1Char(','), Qt::SkipEmptyParts);
                for (QString& part : parts) part = part.trimmed();
                parts.removeAll(id);
                if (above) parts << id;
                lines[i] = key + QStringLiteral("=") +
                           parts.join(QLatin1Char(','));
                return true;
            }
            return false;
        };
        bool hasOrder = updateList(QStringLiteral("Order"));
        bool hasRules = updateList(QStringLiteral("rules"));
        while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
            lines.removeLast();
        if (!hasOrder && !hasRules && above) {
            bool hasGeneral = false;
            for (const QString& line : lines)
                if (line.trimmed() == QStringLiteral("[General]"))
                    hasGeneral = true;
            if (!hasGeneral) lines << QStringLiteral("[General]");
            lines << QStringLiteral("Order=") + id;
        }
        if (above) {
            lines << QString();
            lines << QStringLiteral("[") + id + QStringLiteral("]");
            lines << QStringLiteral(
                "Description=Study Timer mini always on top");
            lines << QStringLiteral("above=true");
            lines << QStringLiteral("aboverule=2");
            lines << QStringLiteral("title=^Study Timer Mini");
            lines << QStringLiteral("titlematch=3");
            lines << QStringLiteral("types=1");
        }
        QDir().mkpath(configDir);
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) return;
        out.write(lines.join(QLatin1Char('\n')).toUtf8());
        out.write("\n");
        if (!out.commit()) return;
        QString gdbus = QStandardPaths::findExecutable(
            QStringLiteral("gdbus"));
        if (gdbus.isEmpty()) return;
        QProcess::startDetached(
            gdbus,
            {QStringLiteral("call"), QStringLiteral("--session"),
             QStringLiteral("--dest"), QStringLiteral("org.kde.KWin"),
             QStringLiteral("--object-path"), QStringLiteral("/KWin"),
             QStringLiteral("--method"),
             QStringLiteral("org.kde.KWin.reconfigure")});
    }
    void kwinSetKeepAbove(bool above) {
        if (m_demo &&
            qEnvironmentVariableIsEmpty("STUDY_TIMER_KWIN_TEST"))
            return;
        QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
        if (!desktop.isEmpty() &&
            !desktop.contains(QStringLiteral("KDE"), Qt::CaseInsensitive))
            return;
        kwinRuleSet(above);
        QString gdbus = QStandardPaths::findExecutable(
            QStringLiteral("gdbus"));
        if (gdbus.isEmpty()) return;
        QString script = QStringLiteral(
            "(function(){"
            "var list = workspace.windowList ? workspace.windowList() "
            ": workspace.clientList();"
            "for (var i = 0; i < list.length; i++) {"
            "var w = list[i];"
            "if (w.caption === \"%1\") w.keepAbove = %2;"
            "}})();")
            .arg(miniCaption(), above ? QStringLiteral("true")
                                      : QStringLiteral("false"));
        QString dir = QStandardPaths::writableLocation(
            QStandardPaths::TempLocation);
        if (dir.isEmpty()) return;
        QString name = QStringLiteral("study-timer-mini-%1-%2")
            .arg(QCoreApplication::applicationPid())
            .arg(++m_kwinScriptSeq);
        QString path = dir + QStringLiteral("/") + name +
                       QStringLiteral(".js");
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return;
        f.write(script.toUtf8());
        f.close();
        QProcess* load = new QProcess;
        connect(load, qOverload<int, QProcess::ExitStatus>(
                          &QProcess::finished),
                [this, load, gdbus, name, path](int,
                                                QProcess::ExitStatus) {
                    QString out = QString::fromUtf8(
                        load->readAllStandardOutput());
                    load->deleteLater();
                    QString digits;
                    for (QChar c : out)
                        if (c.isDigit()) digits += c;
                    auto unload = [gdbus, name, path] {
                        QProcess* proc = new QProcess;
                        connect(proc,
                                qOverload<int, QProcess::ExitStatus>(
                                    &QProcess::finished),
                                [proc, path](int,
                                             QProcess::ExitStatus) {
                                    proc->deleteLater();
                                    QFile::remove(path);
                                });
                        proc->start(
                            gdbus,
                            {QStringLiteral("call"),
                             QStringLiteral("--session"),
                             QStringLiteral("--dest"),
                             QStringLiteral("org.kde.KWin"),
                             QStringLiteral("--object-path"),
                             QStringLiteral("/Scripting"),
                             QStringLiteral("--method"),
                             QStringLiteral(
                                 "org.kde.kwin.Scripting.unloadScript"),
                             name});
                    };
                    if (digits.isEmpty()) {
                        unload();
                        return;
                    }
                    QProcess* run = new QProcess;
                    connect(run,
                            qOverload<int, QProcess::ExitStatus>(
                                &QProcess::finished),
                            [run, unload](int,
                                          QProcess::ExitStatus) {
                                run->deleteLater();
                                unload();
                            });
                    run->start(
                        gdbus,
                        {QStringLiteral("call"),
                         QStringLiteral("--session"),
                         QStringLiteral("--dest"),
                         QStringLiteral("org.kde.KWin"),
                         QStringLiteral("--object-path"),
                         QStringLiteral("/Scripting/Script") + digits,
                         QStringLiteral("--method"),
                         QStringLiteral("org.kde.kwin.Script.run")});
                });
        load->start(gdbus,
                    {QStringLiteral("call"), QStringLiteral("--session"),
                     QStringLiteral("--dest"),
                     QStringLiteral("org.kde.KWin"),
                     QStringLiteral("--object-path"),
                     QStringLiteral("/Scripting"),
                     QStringLiteral("--method"),
                     QStringLiteral("org.kde.kwin.Scripting.loadScript"),
                     path, name});
    }
    void enterMini() {
        if (m_mini) return;
        m_langMenu = false;
        m_helpOpen = false;
        m_pomoInfoOpen = false;
        if (m_soundOpen) closeSoundModal();
        m_preMiniFullScreen = isFullScreen();
        m_preMiniMaximized = isMaximized();
        m_preMiniGeometry = (m_preMiniFullScreen || m_preMiniMaximized)
                                ? normalGeometry() : geometry();
        if (!m_preMiniGeometry.isValid() ||
            m_preMiniGeometry.isEmpty())
            m_preMiniGeometry = QRect(pos(), size());
        QScreen* scr = QGuiApplication::screenAt(
            m_preMiniGeometry.center());
        if (!scr) scr = QGuiApplication::primaryScreen();
        QRect avail = scr ? scr->availableGeometry()
                          : QRect(0, 0, 1280, 800);
        QPoint target = m_hasMiniPos
            ? QPoint(std::clamp(m_miniPos.x(), avail.left(),
                                std::max(avail.left(),
                                         avail.right() - 319)),
                     std::clamp(m_miniPos.y(), avail.top(),
                                std::max(avail.top(),
                                         avail.bottom() - 179)))
            : QPoint(avail.right() - 320 - 24,
                     avail.bottom() - 180 - 24);
        m_mini = true;
        m_miniTransition = true;
        m_hover = BTN_NONE;
        m_pressed = BTN_NONE;
        m_copyHoverIdx = -1;
        setWindowFlags(windowFlags() | Qt::FramelessWindowHint |
                       Qt::WindowStaysOnTopHint);
        setWindowState(windowState() &
                       ~(Qt::WindowMaximized | Qt::WindowFullScreen));
        setMinimumSize(320, 180);
        setMaximumSize(320, 180);
        resize(320, 180);
        move(target);
        setWindowTitle(miniCaption());
        show();
        move(target);
        m_miniTransition = false;
        for (int delay : {0, 150, 400, 900})
            QTimer::singleShot(delay, this, [this] {
                if (m_mini) kwinSetKeepAbove(true);
            });
        QTimer::singleShot(50, this, [this, target] {
            if (m_mini && !m_miniDragging &&
                (pos() - target).manhattanLength() <= 16)
                move(target);
        });
        raise();
        activateWindow();
        setFocus();
        saveState();
        update();
    }
    void exitMini() {
        if (!m_mini) return;
        kwinSetKeepAbove(false);
        setWindowTitle(QStringLiteral("Study Timer"));
        m_miniPos = pos();
        m_hasMiniPos = true;
        m_mini = false;
        m_miniTransition = true;
        m_miniDragging = false;
        m_hover = BTN_NONE;
        m_pressed = BTN_NONE;
        setWindowFlags(windowFlags() & ~Qt::FramelessWindowHint &
                       ~Qt::WindowStaysOnTopHint);
        setMinimumSize(380, 560);
        setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        if (m_preMiniGeometry.isValid() && !m_preMiniGeometry.isEmpty())
            setGeometry(m_preMiniGeometry);
        else
            resize(460, 700);
        show();
        if (m_preMiniFullScreen) showFullScreen();
        else if (m_preMiniMaximized) showMaximized();
        else if (m_preMiniGeometry.isValid() &&
                 !m_preMiniGeometry.isEmpty())
            setGeometry(m_preMiniGeometry);
        m_miniTransition = false;
        raise();
        activateWindow();
        setFocus();
        saveState();
        update();
    }
    void toggleMini() {
        if (m_mini) exitMini();
        else enterMini();
    }
    void toggleFullscreen() {
        if (m_mini) return;
        if (isFullScreen()) {
            if (m_preFullMaximized) showMaximized();
            else {
                showNormal();
                if (m_preFullSize.isValid()) resize(m_preFullSize);
            }
        } else {
            m_preFullMaximized = isMaximized();
            m_preFullSize = normalGeometry().size();
            showFullScreen();
        }
        saveState();
        update();
    }
    void toggleMaximize() {
        if (m_mini) return;
        if (isFullScreen()) { toggleFullscreen(); return; }
        if (isMaximized()) showNormal();
        else showMaximized();
        saveState();
        update();
    }
    void doButton(int id) {
        switch (id) {
            case BTN_SESSION_PILL:
                m_langMenu = false;
                m_exportMenu = false; m_periodMenu = false;
                sessSync();
                m_sessScroll = 0;
                m_sessUi = SESS_DROPDOWN;
                update();
                break;
            case BTN_SESSION_INFO:
                m_langMenu = false;
                m_exportMenu = false; m_periodMenu = false;
                m_sessReturnUi = SESS_NONE;
                m_sessUi = SESS_INFO;
                m_infoScroll = 0;
                update();
                break;
            case BTN_RANKING:
                m_langMenu = false;
                m_exportMenu = false; m_periodMenu = false;
                clearChartTip();
                sessSync();
                m_sessScroll = 0;
                m_sessUi = SESS_RANKING;
                update();
                break;
            case BTN_HELP: m_langMenu = false; m_helpOpen = !m_helpOpen; if (m_helpOpen) m_helpScroll = 0; update(); break;
            case BTN_POMO_INFO: m_langMenu = false; m_pomoInfoOpen = true; m_pomoInfoScroll = 0; update(); break;
            case BTN_POMO_INFO_CLOSE: m_pomoInfoOpen = false; update(); break;
            case BTN_HELP_CLOSE: m_helpOpen = false; update(); break;
            case BTN_MODE_SW: setMode(MODE_STOPWATCH); break;
            case BTN_MODE_TIMER: setMode(MODE_TIMER); break;
            case BTN_MODE_POMO: setMode(MODE_POMODORO); break;
            case BTN_SKIP: pomoSkip(); break;
            case BTN_POMO_FIELD_FOCUS: case BTN_POMO_FIELD_BREAK:
                m_pomoSelectedField = id - BTN_POMO_FIELD_FOCUS;
                m_pomoFieldFresh = true;
                update();
                break;
            case BTN_FIELD_H: case BTN_FIELD_M: case BTN_FIELD_S:
                m_selectedField = id - BTN_FIELD_H;
                m_fieldFresh = true;
                update();
                break;
            case BTN_ALARM_TOGGLE:
                m_alarmOn = !m_alarmOn;
                if (!m_alarmOn) { stopAlarm(); stopAlarmSound(); }
                saveState(); update();
                break;
            case BTN_SOUND: m_langMenu = false; m_soundOpen = true; update(); break;
            case BTN_SOUND_CLOSE: closeSoundModal(); break;
            case BTN_SOUND_CHOOSE: chooseCustomSound(); break;
            case BTN_SOUND_ROW0: case BTN_SOUND_ROW1: case BTN_SOUND_ROW2:
            case BTN_SOUND_ROW3: case BTN_SOUND_ROW4:
                selectSound(id - BTN_SOUND_ROW0, false);
                break;
            case BTN_SOUND_PLAY0: case BTN_SOUND_PLAY1: case BTN_SOUND_PLAY2:
            case BTN_SOUND_PLAY3: case BTN_SOUND_PLAY4:
                selectSound(id - BTN_SOUND_PLAY0, true);
                break;
            case BTN_MAIN: toggleStartPause(); break;
            case BTN_LAP: addLap(); break;
            case BTN_RESTART: restart(); break;
            case BTN_RESET: resetAll(); break;
            case BTN_CLEAR_LAPS:
                m_laps.clear(); m_lapSessions.clear(); m_scrollPx = 0;
                m_copyHoverIdx = m_copiedIdx = -1;
                saveState(); update();
                break;
            case BTN_LANG:
                m_langMenu = !m_langMenu; update(); break;
            case BTN_LANG_ROW0: case BTN_LANG_ROW1: case BTN_LANG_ROW2:
            case BTN_LANG_ROW3: case BTN_LANG_ROW4: case BTN_LANG_ROW5:
                m_lang = id - BTN_LANG_ROW0;
                m_langMenu = false;
                saveState(); update(); break;
            case BTN_THEME: m_dark = !m_dark; saveState(); update(); break;
            case BTN_MINI: toggleMini(); break;
            case BTN_MINI_EXIT: exitMini(); break;
            case BTN_MINI_PLAY: toggleStartPause(); break;
            case BTN_MINI_CLOSE: close(); break;
            case BTN_MIN: showMinimized(); break;
            case BTN_MAX: toggleMaximize(); break;
            case BTN_CLOSE: close(); break;
            case BTN_GITHUB:
                QDesktopServices::openUrl(
                    QUrl(QStringLiteral("https://github.com/Felpscripter")));
                break;
            default: break;
        }
    }

    void mouseMoveEvent(QMouseEvent* e) override {
        if (m_editDragging && (e->buttons() & Qt::LeftButton)) {
            editSetCaret(editPosAt(e->position()), true);
            return;
        }
        if (m_miniDragging && (e->buttons() & Qt::LeftButton)) {
            move(e->globalPosition().toPoint() - m_miniDragOffset);
            return;
        }
        if (m_sessUi != SESS_NONE && !m_mini) {
            int kind, idx;
            sessHit(computeLayout(), scale(), e->position(), kind, idx);
            bool changed = kind != m_sessHoverKind ||
                           idx != m_sessHoverIdx;
            m_sessHoverKind = kind;
            m_sessHoverIdx = idx;
            bool tipHit = false;
            if (m_sessUi == SESS_RANKING) {
                int bucket, session;
                if (!m_exportMenu && !m_periodMenu &&
                    sessChartSegmentHit(scale(), e->position(),
                                        bucket, session)) {
                    tipHit = true;
                    if (bucket != m_chartTipBucket ||
                        session != m_chartTipSession ||
                        m_chartTipPos != e->position()) {
                        m_chartTipBucket = bucket;
                        m_chartTipSession = session;
                        m_chartTipPos = e->position();
                        m_chartTipPinned = false;
                        changed = true;
                    }
                } else if (!m_chartTipPinned &&
                           m_chartTipBucket >= 0) {
                    clearChartTip();
                    changed = true;
                }
            }
            if (changed) {
                if (m_sessUi == SESS_RANKING)
                    update(sessRankingCard(scale())
                               .adjusted(-4, -4, 4, 4)
                               .toAlignedRect());
                else
                    update();
            }
            int hit = hitButton(computeLayout(), e->position());
            bool overInput = m_sessUi == SESS_EDIT &&
                             editInputRect(scale()).contains(e->position());
            setCursor(overInput ? Qt::IBeamCursor
                      : kind != 0 || tipHit || hit != BTN_NONE
                          ? Qt::PointingHandCursor
                          : Qt::ArrowCursor);
            return;
        }
        Layout L = computeLayout();
        int hit = hitButton(L, e->position());
        int copyHit = (m_mini || m_helpOpen || m_soundOpen ||
                       m_pomoInfoOpen || m_langMenu)
                          ? -1 : markerCopyHit(L, scale(), e->position());
        if (copyHit != m_copyHoverIdx) {
            m_copyHoverIdx = copyHit;
            update();
        }
        if (hit != m_hover) {
            m_hover = hit;
            if (m_hoverTimer) m_hoverTimer->start();
            update();
        }
        setCursor(copyHit >= 0 ||
                          (hit != BTN_NONE && buttonEnabled(hit))
                      ? Qt::PointingHandCursor
                      : m_mini ? Qt::OpenHandCursor : Qt::ArrowCursor);
        QString tip = hit == BTN_MINI
                          ? T("Mini mode", "Modo mini") +
                                QStringLiteral(" (M)")
                          : hit == BTN_MINI_EXIT
                                ? T("Exit mini mode",
                                    "Sair do modo mini") +
                                      QStringLiteral(" (M)")
                                : QString();
        if (toolTip() != tip) setToolTip(tip);
    }
    void leaveEvent(QEvent*) override {
        if (m_chartTipBucket >= 0 && !m_chartTipPinned) {
            clearChartTip();
            update();
        }
        if (m_copyHoverIdx != -1) { m_copyHoverIdx = -1; update(); }
        if (m_hover != BTN_NONE) {
            m_hover = BTN_NONE;
            if (m_hoverTimer) m_hoverTimer->start();
            update();
        }
    }
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() != Qt::LeftButton) return;
        Layout L = computeLayout();
        if (m_mini) {
            int hit = hitButton(L, e->position());
            if (hit != BTN_NONE && buttonEnabled(hit)) {
                m_pressed = hit;
                update();
            } else if (hit == BTN_NONE) {
                bool moved = windowHandle() &&
                             windowHandle()->startSystemMove();
                if (!moved) {
                    m_miniDragging = true;
                    m_miniDragOffset =
                        e->globalPosition().toPoint() - pos();
                    setCursor(Qt::ClosedHandCursor);
                }
            }
            setFocus();
            return;
        }
        if (m_langMenu && m_sessUi == SESS_NONE && !m_helpOpen &&
            !m_soundOpen && !m_pomoInfoOpen) {
            int hit = hitButton(L, e->position());
            if (hit >= BTN_LANG_ROW0 && hit <= BTN_LANG_ROW5)
                doButton(hit);
            else {

                m_langMenu = false;
                update();
            }
            setFocus();
            return;
        }
        if (m_sessUi != SESS_NONE) {
            int winHit = hitButton(L, e->position());
            if (winHit == BTN_CLOSE || winHit == BTN_MAX ||
                winHit == BTN_MIN) {
                m_pressed = winHit;
                update();
                setFocus();
                return;
            }
            int kind, idx;
            sessHit(L, scale(), e->position(), kind, idx);
            if (m_sessUi == SESS_INFO && kind == 0) {

                QRectF card = sessInfoCardRect(scale());
                if (!card.contains(e->position()))
                    kind = 12;
            }
            if (m_sessUi == SESS_RANKING && kind == 0 && !m_exportMenu &&
                !m_periodMenu) {

                QRectF card = sessRankingCard(scale());
                if (!card.contains(e->position()))
                    kind = 13;
            }
            if (m_sessUi == SESS_RANKING && kind == 0 &&
                !m_exportMenu && !m_periodMenu) {
                int bucket, session;
                if (sessChartSegmentHit(scale(), e->position(),
                                        bucket, session)) {
                    m_chartTipBucket = bucket;
                    m_chartTipSession = session;
                    m_chartTipPos = e->position();
                    m_chartTipPinned = true;
                    update(sessRankingCard(scale())
                               .adjusted(-4, -4, 4, 4)
                               .toAlignedRect());
                    setFocus();
                    return;
                }
            }
            if (m_sessUi == SESS_EDIT &&
                editInputRect(scale()).contains(e->position())) {
                int pos = editPosAt(e->position());
                bool extend = e->modifiers() & Qt::ShiftModifier;
                if (!extend) m_editAnchor = pos;
                m_editCaret = pos;
                m_editDragging = true;
                editBlinkReset();
                setFocus();
                update();
                return;
            }
            sessHandleClick(kind, idx);
            setFocus();
            return;
        }
        if (m_soundOpen && !L.soundCard.contains(e->position())) {
            closeSoundModal();
            return;
        }
        if (m_helpOpen && !L.helpCard.contains(e->position()) &&
            !L.helpBtn.contains(e->position())) {
            m_helpOpen = false;
            update();
            return;
        }
        if (m_pomoInfoOpen && !L.pomoInfoCard.contains(e->position())) {
            m_pomoInfoOpen = false;
            update();
            return;
        }
        if (!m_helpOpen && !m_soundOpen && !m_pomoInfoOpen) {
            int copyHit = markerCopyHit(L, scale(), e->position());
            if (copyHit >= 0) {
                m_pressedCopyIdx = copyHit;
                m_copyHoverIdx = copyHit;
                update();
                setFocus();
                return;
            }
        }
        int hit = hitButton(L, e->position());
        if (hit != BTN_NONE && buttonEnabled(hit)) {
            m_pressed = hit;
            if (m_hoverTimer) m_hoverTimer->start();
            update();
        }
        setFocus();
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() != Qt::LeftButton) return;
        if (m_editDragging) {
            m_editDragging = false;
            update();
            return;
        }
        if (m_miniDragging) {
            m_miniDragging = false;
            setCursor(Qt::OpenHandCursor);
            if (!m_demo) saveState();
            return;
        }
        if (m_pressedCopyIdx >= 0) {
            int pressedCopy = m_pressedCopyIdx;
            m_pressedCopyIdx = -1;
            if (markerCopyHit(computeLayout(), scale(), e->position()) ==
                pressedCopy)
                copyMarker(pressedCopy);
            else
                update();
            return;
        }
        int hit = hitButton(computeLayout(), e->position());
        int pressed = m_pressed;
        m_pressed = BTN_NONE;
        if (m_hoverTimer) m_hoverTimer->start();
        update();
        if (pressed != BTN_NONE && hit == pressed && buttonEnabled(pressed))
            doButton(pressed);
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override {
        if (m_sessUi == SESS_EDIT &&
            editInputRect(scale()).contains(e->position())) {
            m_editAnchor = 0;
            editSetCaret(int(m_editText.size()), true);
            return;
        }
        if (m_mini || m_sessUi != SESS_NONE || m_soundOpen) return;
        Layout L = computeLayout();
        if (L.ring.contains(e->position()) ||
            e->position().y() < L.titleH)
            toggleFullscreen();
    }
    void wheelEvent(QWheelEvent* e) override {
        if (m_mini || m_langMenu) return;
        if (m_helpOpen) {
            int d = e->angleDelta().y();
            if (d != 0) {
                m_helpScroll = std::max(qreal(0), m_helpScroll +
                    (d < 0 ? 54 : -54) * scale());
                update();
            }
            return;
        }
        if (m_soundOpen) return;
        int delta = e->angleDelta().y();
        if (m_pomoInfoOpen) {
            if (delta != 0) {
                m_pomoInfoScroll = std::max(qreal(0), m_pomoInfoScroll +
                    (delta < 0 ? 54 : -54) * scale());
                update();
            }
            return;
        }
        if (m_sessUi == SESS_INFO) {
            if (delta != 0) {
                m_infoScroll = std::max(qreal(0), m_infoScroll +
                    (delta < 0 ? 54 : -54) * scale());
                update();
            }
            return;
        }
        if (delta == 0) return;
        if (m_sessUi == SESS_DROPDOWN || m_sessUi == SESS_RANKING) {
            int total = m_sessUi == SESS_RANKING
                            ? int(m_sessions.size())
                            : sessListCount() + 1;
            int vis = m_sessUi == SESS_DROPDOWN
                          ? std::min(total, 7)
                          : sessRankingVisible(scale());
            int maxScroll = std::max(0, total - vis);
            m_sessScroll = std::clamp(m_sessScroll + (delta < 0 ? 1 : -1),
                                      0, maxScroll);
            update();
            return;
        }
        if (m_sessUi != SESS_NONE) return;
        if (m_mode == MODE_POMODORO) {
            Layout L = computeLayout();
            for (int i = 0; i < 2; ++i) {
                if (L.pomoFieldRect[i].contains(e->position())) {
                    m_pomoSelectedField = i;
                    pomoAdjustField(delta > 0 ? 1 : -1);
                    return;
                }
            }
            return;
        }
        if (m_mode == MODE_TIMER) {
            Layout L = computeLayout();
            for (int i = 0; i < 3; ++i) {
                if (L.fieldRect[i].contains(e->position())) {
                    m_selectedField = i;
                    adjustField(delta > 0 ? 1 : -1);
                    return;
                }
            }
            return;
        }
        m_scrollPx -= delta / 120.0 * 48.0 * scale();
        if (m_scrollPx < 0) m_scrollPx = 0;
        m_copyHoverIdx = markerCopyHit(computeLayout(), scale(),
                                       e->position());
        update();
    }
    void inputMethodEvent(QInputMethodEvent* e) override {
        if (m_sessUi != SESS_EDIT) {
            QWidget::inputMethodEvent(e);
            return;
        }
        m_editPreedit = e->preeditString();
        if (!e->commitString().isEmpty())
            editInsert(e->commitString());
        editBlinkReset();
        update();
        e->accept();
    }
    QVariant inputMethodQuery(Qt::InputMethodQuery q) const override {
        if (m_sessUi == SESS_EDIT) {
            if (q == Qt::ImEnabled) return true;
            if (q == Qt::ImCursorPosition) return m_editCaret;
            if (q == Qt::ImAnchorPosition) return m_editAnchor;
            if (q == Qt::ImSurroundingText) return m_editText;
            if (q == Qt::ImCurrentSelection)
                return m_editText.mid(std::min(m_editAnchor, m_editCaret),
                                      std::abs(m_editCaret - m_editAnchor));
            if (q == Qt::ImCursorRectangle)
                return editInputRect(scale()).toRect();
            if (q == Qt::ImHints)
                return int(Qt::ImhNoPredictiveText);
        }
        return QWidget::inputMethodQuery(q);
    }
    void keyPressEvent(QKeyEvent* e) override {
        if (m_sessUi == SESS_EDIT) {
            bool ctrl = e->modifiers() & Qt::ControlModifier;
            bool shift = e->modifiers() & Qt::ShiftModifier;
            int key = e->key();
            if (key == Qt::Key_Escape) {
                m_sessUi = m_sessReturnUi; update();
            } else if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                sessConfirmEdit();
            } else if (ctrl && key == Qt::Key_A) {
                m_editAnchor = 0;
                editSetCaret(int(m_editText.size()), true);
            } else if (ctrl && (key == Qt::Key_C || key == Qt::Key_X)) {
                if (m_editAnchor != m_editCaret) {
                    QGuiApplication::clipboard()->setText(
                        m_editText.mid(editSelStart(),
                                       editSelEnd() - editSelStart()));
                    if (key == Qt::Key_X) {
                        editDeleteSelection();
                        m_editError = false;
                        editBlinkReset();
                        update();
                    }
                }
            } else if (ctrl && key == Qt::Key_V) {
                editInsert(QGuiApplication::clipboard()->text()
                               .simplified());
            } else if (key == Qt::Key_Left) {
                if (!shift && m_editAnchor != m_editCaret)
                    editSetCaret(editSelStart(), false);
                else
                    editSetCaret(m_editCaret - 1, shift);
            } else if (key == Qt::Key_Right) {
                if (!shift && m_editAnchor != m_editCaret)
                    editSetCaret(editSelEnd(), false);
                else
                    editSetCaret(m_editCaret + 1, shift);
            } else if (key == Qt::Key_Home) {
                editSetCaret(0, shift);
            } else if (key == Qt::Key_End) {
                editSetCaret(int(m_editText.size()), shift);
            } else if (key == Qt::Key_Backspace) {
                if (!editDeleteSelection() && m_editCaret > 0) {
                    m_editText.remove(m_editCaret - 1, 1);
                    --m_editCaret;
                    m_editAnchor = m_editCaret;
                }
                m_editError = false;
                editBlinkReset();
                update();
            } else if (key == Qt::Key_Delete) {
                if (!editDeleteSelection() &&
                    m_editCaret < int(m_editText.size()))
                    m_editText.remove(m_editCaret, 1);
                m_editError = false;
                editBlinkReset();
                update();
            } else if (!ctrl && !e->text().isEmpty() &&
                       e->text()[0].isPrint()) {
                editInsert(e->text());
            }
            return;
        }
        if (m_sessUi != SESS_NONE) {
            if (e->key() == Qt::Key_Escape) {
                if (m_sessUi == SESS_RANKING &&
                    (m_exportMenu || m_periodMenu)) {
                    m_exportMenu = false; m_periodMenu = false;
                }
                else if (m_sessUi == SESS_INFO) m_sessUi = m_sessReturnUi;
                else if (m_sessUi == SESS_DELETE) m_sessUi = SESS_DROPDOWN;
                else m_sessUi = SESS_NONE;
                update();
            } else if (e->key() == Qt::Key_Return ||
                       e->key() == Qt::Key_Enter) {
                if (m_sessUi == SESS_DELETE) sessHandleClick(11, -2);
            } else if (e->key() == Qt::Key_F11) toggleFullscreen();
            return;
        }
        if (m_langMenu) {
            if (e->key() == Qt::Key_Escape) {
                m_langMenu = false; update();
            } else if (e->key() == Qt::Key_F11) toggleFullscreen();
            return;
        }
        if (e->isAutoRepeat()) return;
        if (m_helpOpen) {
            if (e->key() == Qt::Key_Escape) { m_helpOpen = false; update(); }
            else if (e->key() == Qt::Key_F11) toggleFullscreen();
            return;
        }
        if (m_pomoInfoOpen) {
            if (e->key() == Qt::Key_Escape) { m_pomoInfoOpen = false; update(); }
            else if (e->key() == Qt::Key_F11) toggleFullscreen();
            return;
        }
        if (m_soundOpen) {
            if (e->key() == Qt::Key_Escape) closeSoundModal();
            else if (e->key() == Qt::Key_F11) toggleFullscreen();
            return;
        }
        bool ctrl = e->modifiers() & Qt::ControlModifier;
        if (m_mode == MODE_POMODORO && !ctrl) {
            if (e->key() >= Qt::Key_0 && e->key() <= Qt::Key_9) {
                pomoTypeDigit(e->key() - Qt::Key_0);
                return;
            }
            switch (e->key()) {
                case Qt::Key_Tab:
                case Qt::Key_Right:
                    m_pomoSelectedField = (m_pomoSelectedField + 1) % 2;
                    m_pomoFieldFresh = true; update(); return;
                case Qt::Key_Left:
                    m_pomoSelectedField = (m_pomoSelectedField + 1) % 2;
                    m_pomoFieldFresh = true; update(); return;
                case Qt::Key_Up: pomoAdjustField(1); return;
                case Qt::Key_Down: pomoAdjustField(-1); return;
                case Qt::Key_Return:
                case Qt::Key_Enter: toggleStartPause(); return;
                case Qt::Key_N: pomoSkip(); return;
                default: break;
            }
        }
        if (m_mode == MODE_TIMER && !ctrl) {
            if (e->key() >= Qt::Key_0 && e->key() <= Qt::Key_9) {
                typeDigit(e->key() - Qt::Key_0);
                return;
            }
            switch (e->key()) {
                case Qt::Key_Tab:
                case Qt::Key_Right:
                    m_selectedField = (m_selectedField + 1) % 3;
                    m_fieldFresh = true; update(); return;
                case Qt::Key_Left:
                    m_selectedField = (m_selectedField + 2) % 3;
                    m_fieldFresh = true; update(); return;
                case Qt::Key_Up: adjustField(1); return;
                case Qt::Key_Down: adjustField(-1); return;
                case Qt::Key_Return:
                case Qt::Key_Enter: toggleStartPause(); return;
                default: break;
            }
        }
        switch (e->key()) {
            case Qt::Key_Space: toggleStartPause(); break;
            case Qt::Key_L: if (m_mode == MODE_STOPWATCH) addLap(); break;
            case Qt::Key_R: restart(); break;
            case Qt::Key_T: doButton(BTN_THEME); break;
            case Qt::Key_M: if (!ctrl) toggleMini(); break;
            case Qt::Key_F11: toggleFullscreen(); break;
            case Qt::Key_Escape: if (isFullScreen()) toggleFullscreen(); break;
            case Qt::Key_Delete:
                if (m_mode != MODE_STOPWATCH || elapsedMs() >= 10)
                    resetAll();
                break;
            case Qt::Key_C: if (ctrl) copyTime(); break;
            default: QWidget::keyPressEvent(e); break;
        }
    }

private:
    bool m_demo = false;
    bool m_dark = true;
    int m_lang = 0;
    bool m_running = false;
    qint64 m_accumMs = 0;
    Clock::time_point m_steadyStart;
    std::vector<qint64> m_laps;

    std::vector<QString> m_lapSessions;
    qreal m_scrollPx = 0;
    int m_mode = MODE_STOPWATCH;
    qint64 m_timerDurationMs = 25LL * 60 * 1000;
    qint64 m_timerRemainingMs = 25LL * 60 * 1000;
    bool m_timerRunning = false, m_timerFinished = false;
    Clock::time_point m_timerSteadyStart;
    bool m_alarmOn = true, m_alarmRinging = false, m_flashPhase = false;
    qint64 m_lastFlashMs = 0, m_lastSaveMs = 0;
    bool m_timerExpiredWhileClosed = false;
    int m_selectedField = 1;
    bool m_fieldFresh = true;
    int m_pomoFocusMin = 25, m_pomoBreakMin = 5;
    int m_pomoPhase = PHASE_FOCUS, m_pomoCycle = 1;
    qint64 m_pomoRemainingMs = 25LL * 60 * 1000;
    bool m_pomoRunning = false;
    Clock::time_point m_pomoSteadyStart;
    int m_pomoSelectedField = 0;
    bool m_pomoFieldFresh = true;
    bool m_helpOpen = false;
    qreal m_helpScroll = 0;
    qreal m_infoScroll = 0;
    qreal m_pomoInfoScroll = 0;
    bool m_pomoInfoOpen = false;
    bool m_soundOpen = false;
    int m_alarmSound = 0;
    QString m_alarmCustomFile;
    QString m_alarmCustomName;
    QString m_soundNote;
    std::vector<Session> m_sessions;
    int m_activeSession = -1;
    bool m_sessionAsk = true;
    qint64 m_sessLastMs = 0;
    qint64 m_sessUiTickMs = 0;
    bool m_sessCounting = false;
    int m_sessUi = SESS_NONE;
    int m_sessReturnUi = SESS_NONE;
    int m_editIdx = -1, m_deleteIdx = -1;
    QString m_editText, m_editErrorText, m_editPreedit;
    bool m_editError = false;
    int m_editCaret = 0, m_editAnchor = 0;
    bool m_editBlink = true, m_editDragging = false;
    QTimer* m_editBlinkTimer = nullptr;
    int m_sessScroll = 0;
    int m_sessHoverKind = 0, m_sessHoverIdx = -2;
    int m_hover = BTN_NONE, m_pressed = BTN_NONE;
    int m_copyHoverIdx = -1, m_pressedCopyIdx = -1, m_copiedIdx = -1;
    bool m_langMenu = false;
    bool m_exportMenu = false;
    bool m_periodMenu = false;
    int m_chartPeriod = 0;

    int m_chartTipBucket = -1, m_chartTipSession = -1;
    QPointF m_chartTipPos{-1, -1};
    bool m_chartTipPinned = false;
    QSize m_savedSize, m_preFullSize;
    bool m_preFullMaximized = false;
    bool m_mini = false;
    QRect m_preMiniGeometry;
    bool m_preMiniMaximized = false, m_preMiniFullScreen = false;
    QPoint m_miniPos;
    bool m_hasMiniPos = false;
    bool m_miniDragging = false;
    bool m_miniTransition = false;
    QPoint m_miniDragOffset;
    QTimer* m_miniSaveTimer = nullptr;
    int m_kwinScriptSeq = 0;
    bool m_demoMaximized = false;
    bool m_hasSavedSize = false;
    QPixmap m_bgCache;
    QSize m_bgSize;
    bool m_bgDark = true;
    qreal m_bgScale = 0;
    qreal m_bgSuperSample = 0;
    int m_transFrom = -1;
    qint64 m_transStartMs = 0;
    qreal m_transFrozen = -1;
    QPixmap m_transOld, m_transNew;
    QTimer* m_transTimer = nullptr;
    qreal m_btnAmt[64] = {};
    QTimer* m_hoverTimer = nullptr;
    QTimer* m_copiedTimer = nullptr;
    qint64 m_hoverLastMs = 0;
    QTimer* m_tick = nullptr;
    QTimer* m_alarmLimit = nullptr;
    QMediaPlayer* m_player = nullptr;
    QAudioOutput* m_audioOut = nullptr;
    QSoundEffect* m_effect = nullptr;
    QTimer* m_effectWatchdog = nullptr;
    bool m_effectPending = false, m_effectStarted = false;
    bool m_playActive = false, m_playLoop = false, m_playPreview = false;
    bool m_playCustom = false, m_playFellBack = false;
    bool m_playTriedEffect = false;
    int m_playLeft = 0, m_playTimes = 1, m_playStage = 2;
    QString m_playPath;
};

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    if (qEnvironmentVariableIsEmpty("QT_MEDIA_BACKEND")) {
        for (const QString& path : QCoreApplication::libraryPaths()) {
            if (QFileInfo::exists(
                    path + "/multimedia/libffmpegmediaplugin.so")) {
                qputenv("QT_MEDIA_BACKEND", "ffmpeg");
                break;
            }
        }
    }

    for (const char* f : {":/fonts/Poppins-Regular.ttf",
                          ":/fonts/Poppins-Medium.ttf",
                          ":/fonts/Poppins-SemiBold.ttf",
                          ":/fonts/ChakraPetch-SemiBold.ttf"})
        QFontDatabase::addApplicationFont(QString::fromLatin1(f));
    QApplication::setFont(QFont(QStringLiteral("Poppins")));
    QApplication::setApplicationName(QStringLiteral("study-timer"));
    QApplication::setApplicationDisplayName(QStringLiteral("Study Timer"));
    QApplication::setOrganizationName(QStringLiteral("Felpscripter"));
    QApplication::setApplicationVersion(QStringLiteral("1.10.4"));

    QStringList args = app.arguments();
    int testIdx = args.indexOf(QStringLiteral("--test-sessions"));
    if (testIdx >= 0) {
        StudyTimer w;
        QString what = testIdx + 1 < args.size() ? args[testIdx + 1]
                                                 : QStringLiteral("print");
        if (what == QStringLiteral("setup")) w.testSessionsSetup();
        else w.printSessions();
        return 0;
    }
    if (args.contains(QStringLiteral("--test-audio"))) {
        StudyTimer w(true);
        return w.testAudio() ? 0 : 1;
    }
    if (args.contains(QStringLiteral("--test-textinput"))) {
        StudyTimer w(true);
        return w.testTextInput() ? 0 : 1;
    }
    if (args.contains(QStringLiteral("--bench-paint"))) {
        StudyTimer w(true);
        w.benchPaint();
        return 0;
    }
    if (args.contains(QStringLiteral("--bench-transition"))) {
        StudyTimer w(true);
        w.show();
        app.processEvents();
        qInfo("transition frame: %.2f ms", w.benchTransition());
        return 0;
    }
    int shotIdx = args.indexOf(QStringLiteral("--screenshot"));
    if (shotIdx >= 0 && shotIdx + 2 < args.size()) {

        StudyTimer w(true);
        if (args[shotIdx + 1].startsWith(QStringLiteral("pomodoro-info"))) {
            if (args[shotIdx + 1].contains(QStringLiteral("-light")))
                w.setDemoLight();
            w.setDemoPomoInfo(args[shotIdx + 1].contains(QStringLiteral("-pt")));
        }
        else if (args[shotIdx + 1].startsWith(QStringLiteral("session-edit"))) { w.setDemoSessionEdit(); } else if (args[shotIdx + 1].startsWith(QStringLiteral("session-info"))) {
            if (args[shotIdx + 1].contains(QStringLiteral("-light")))
                w.setDemoLight();
            w.setDemoSessionInfo();
        } else if (args[shotIdx + 1].startsWith(QStringLiteral("sessions"))) {
            if (args[shotIdx + 1].endsWith("-light")) w.setDemoLight();
            w.setDemoSessions();
        } else if (args[shotIdx + 1].startsWith(
                       QStringLiteral("long-session"))) {
            w.setDemoLongSession();
        } else if (args[shotIdx + 1].startsWith(QStringLiteral("export")) ||
                   args[shotIdx + 1].startsWith(
                       QStringLiteral("ranking-export"))) {
            if (args[shotIdx + 1].contains(QStringLiteral("-light")))
                w.setDemoLight();
            w.setDemoRankingExport();
        } else if (args[shotIdx + 1].startsWith(
                       QStringLiteral("ranking-charttip"))) {
            w.setDemoRankingTip();
        } else if (args[shotIdx + 1].startsWith(
                       QStringLiteral("ranking-many"))) {
            w.setDemoRankingMany();
        } else if (args[shotIdx + 1].startsWith(
                       QStringLiteral("ranking-empty"))) {
            w.setDemoRankingEmpty();
        } else if (args[shotIdx + 1].startsWith(
                       QStringLiteral("ranking-30d"))) {
            w.setDemoRankingPeriod(1);
        } else if (args[shotIdx + 1].startsWith(
                       QStringLiteral("ranking-3m"))) {
            w.setDemoRankingPeriod(2);
        } else if (args[shotIdx + 1].startsWith(
                       QStringLiteral("ranking-1y"))) {
            w.setDemoRankingPeriod(3);
        } else if (args[shotIdx + 1].startsWith(QStringLiteral("ranking"))) {
            if (args[shotIdx + 1].endsWith("-light")) w.setDemoLight();
            w.setDemoRanking();
        } else if (args[shotIdx + 1].startsWith(QStringLiteral("sound"))) {
            if (args[shotIdx + 1].contains(QStringLiteral("-light")))
                w.setDemoLight();
            w.setDemoSound();
        } else if (args[shotIdx + 1].startsWith(
                       QStringLiteral("lang-menu"))) {
            w.setDemoLangMenu();
        } else if (args[shotIdx + 1].startsWith(QStringLiteral("help"))) {
            w.setDemoHelp();
        } else if (args[shotIdx + 1].startsWith(QStringLiteral("mini"))) {
            if (args[shotIdx + 1].contains(QStringLiteral("timer")))
                w.setDemoMode(MODE_TIMER);
            else if (args[shotIdx + 1].contains(
                         QStringLiteral("pomodoro")))
                w.setDemoMode(MODE_POMODORO);
            if (args[shotIdx + 1].contains(QStringLiteral("-light")))
                w.setDemoLight();
            w.setDemoMini();
        } else {
            w.setDemoMode(args[shotIdx + 1].startsWith("timer") ? MODE_TIMER
                          : args[shotIdx + 1].startsWith("pomodoro")
                              ? MODE_POMODORO : MODE_STOPWATCH);
            if (args[shotIdx + 1].endsWith("-light")) w.setDemoLight();
        }
        if (args[shotIdx + 1].contains(QStringLiteral("-pt")))
            w.setDemoPt();

        if (args[shotIdx + 1].contains(QStringLiteral("-es")))
            w.setDemoLang(2);
        else if (args[shotIdx + 1].contains(QStringLiteral("-fr")))
            w.setDemoLang(3);
        else if (args[shotIdx + 1].contains(QStringLiteral("-de")))
            w.setDemoLang(4);
        else if (args[shotIdx + 1].contains(QStringLiteral("-it")))
            w.setDemoLang(5);
        if (shotIdx + 3 < args.size()) {
            QStringList wh = args[shotIdx + 3].split('x');
            if (wh.size() == 2) w.resize(wh[0].toInt(), wh[1].toInt());
        }
        w.show();
        app.processEvents();
        if (args[shotIdx + 1] == QStringLiteral("transition")) {
            w.setDemoTransition();
            app.processEvents();
        } else if (args[shotIdx + 1] == QStringLiteral("maximized")) {
            w.setDemoMaximized();
            app.processEvents();
        } else if (args[shotIdx + 1] == QStringLiteral("hover")) {
            w.setDemoHover();
            app.processEvents();
        }
        bool ok = w.grab().save(args[shotIdx + 2]);
        return ok ? 0 : 1;
    }

    StudyTimer w;
    w.show();
    return app.exec();
}
