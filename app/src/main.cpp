// Study Timer - cross-platform (Qt 6 Widgets), version 1.5.1
// Stopwatch + countdown timer by Luiz Felipe Ribeiro (@Felpscripter).
// Minimalist monochrome design, light/dark themes, English/Portuguese.
// State is saved on disk so closing the app never loses time, laps or theme.
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGuiApplication>
#include <QIcon>
#include <QKeyEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSaveFile>
#include <QSoundEffect>
#include <QStandardPaths>
#include <QPalette>
#include <QStyleHints>
#include <QTimer>
#include <QUrl>
#include <QWheelEvent>
#include <QWidget>
#include <algorithm>
#include <chrono>
#include <cmath>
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

// Original alarm melody, synthesized in code (sine harmonics + bell
// envelope). No audio files, no third-party sounds: 100% original.
static QByteArray BuildAlarmWav() {
    struct Note { double freq; double seconds; };
    const Note notes[] = {
        {659.25, 0.16}, {783.99, 0.16}, {987.77, 0.34}, {880.00, 0.16},
        {783.99, 0.16}, {659.25, 0.46}, {587.33, 0.16}, {659.25, 0.72},
    };
    const int sampleRate = 44100;
    const double gap = 0.045;
    std::vector<qint16> samples;
    for (const Note& note : notes) {
        int count = int(note.seconds * sampleRate);
        for (int i = 0; i < count; ++i) {
            double t = double(i) / sampleRate;
            double attack = std::min(1.0, t / 0.008);
            double envelope = attack * std::exp(-3.2 * t / note.seconds);
            double wave = std::sin(2 * M_PI * note.freq * t)
                        + 0.45 * std::sin(4 * M_PI * note.freq * t)
                        + 0.18 * std::sin(6 * M_PI * note.freq * t);
            double value = 0.52 * envelope * wave / 1.63;
            samples.push_back(qint16(value * 32767));
        }
        samples.insert(samples.end(), int(gap * sampleRate), 0);
    }
    // short pause baked in, so looping repeats with breathing room
    samples.insert(samples.end(), int(0.6 * sampleRate), 0);

    QByteArray wav;
    auto put32 = [&](quint32 v) { wav.append(reinterpret_cast<const char*>(&v), 4); };
    auto put16 = [&](quint16 v) { wav.append(reinterpret_cast<const char*>(&v), 2); };
    quint32 dataBytes = quint32(samples.size() * 2);
    wav.append("RIFF"); put32(36 + dataBytes); wav.append("WAVEfmt ");
    put32(16); put16(1); put16(1); put32(sampleRate); put32(sampleRate * 2);
    put16(2); put16(16); wav.append("data"); put32(dataBytes);
    wav.append(reinterpret_cast<const char*>(samples.data()), int(dataBytes));
    return wav;
}

enum BtnId {
    BTN_NONE = 0, BTN_THEME, BTN_PIN, BTN_FULL, BTN_LAP, BTN_MAIN,
    BTN_RESTART, BTN_RESET, BTN_EXPORT, BTN_COPY, BTN_CLEAR_LAPS,
    BTN_GITHUB, BTN_MODE_SW, BTN_MODE_TIMER, BTN_ALARM_TOGGLE,
    BTN_TEST_SOUND, BTN_FIELD_H, BTN_FIELD_M, BTN_FIELD_S,
    BTN_HELP, BTN_HELP_CLOSE, BTN_LANG, BTN_CLOSE
};
enum AppMode { MODE_STOPWATCH = 0, MODE_TIMER = 1 };

struct Layout {
    qreal pad, titleH;
    QRectF themeBtn, pinBtn, fullBtn, closeBtn, helpBtn, langBtn, githubLink;
    QRectF modeSeg, modeSwBtn, modeTimerBtn, ring;
    QRectF lapBtn, mainBtn, restartBtn;
    QRectF resetLink, copyLink, exportLink;
    QRectF lapsCard, clearLapsBtn, fieldRect[3];
    QRectF helpCard, helpCloseBtn;
};

class StudyTimer : public QWidget {
public:
    explicit StudyTimer(bool demo = false) : m_demo(demo) {
        setWindowTitle(QStringLiteral("Study Timer"));
        setWindowIcon(QIcon(QStringLiteral(":/study-timer.svg")));
        setMinimumSize(420, 640);
        resize(460, 700);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);

        #if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        m_dark = QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
#else
        m_dark = QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
#endif
        m_pt = QLocale::system().language() == QLocale::Portuguese;
        loadState();
        if (m_hasSavedSize) resize(m_savedSize);
        if (demo) {  // screenshot mode: dark, English, populated
            m_dark = true; m_pt = false; m_helpOpen = false;
            m_accumMs = 754321; m_running = false;
            m_laps = {61230, 121450, 179980, 243210};
            m_timerDurationMs = m_timerRemainingMs = 25LL * 60 * 1000;
            m_timerRunning = false; m_timerFinished = false;
        }

        m_tick = new QTimer(this);
        m_tick->setInterval(15);
        connect(m_tick, &QTimer::timeout, this, [this] { onTick(); });
        refreshTimer();

        m_alarmLimit = new QTimer(this);
        m_alarmLimit->setSingleShot(true);
        connect(m_alarmLimit, &QTimer::timeout, this, [this] {
            if (m_sound) m_sound->stop();  // sound stops after 5 min
        });

        if (m_timerExpiredWhileClosed && !demo)
            QTimer::singleShot(0, this, [this] { finishTimer(); });
    }

    void setDemoMode(int mode) { m_mode = mode; update(); }

protected:
    void closeEvent(QCloseEvent* e) override {
        stopAlarmSound();
        if (!m_demo) saveState();
        QWidget::closeEvent(e);
    }
    void resizeEvent(QResizeEvent* e) override {
        QWidget::resizeEvent(e);
        update();
    }

    // ------------------------------------------------------------- layout --
    qreal scale() const {
        if (!isFullScreen()) return 1.0;
        qreal f = std::min(width() / 460.0, height() / 700.0);
        return std::max(1.0, std::min(f, 2.0));
    }
    Layout computeLayout() const {
        qreal s = scale(), w = width(), h = height();
        Layout L;
        L.pad = 24 * s; L.titleH = 48 * s;
        qreal btnY = 10 * s, btnH = 28 * s;
        L.closeBtn = QRectF(w - 12 * s - 36 * s, btnY, 36 * s, btnH);
        L.fullBtn  = QRectF(L.closeBtn.x() - 4 * s - 36 * s, btnY, 36 * s, btnH);
        L.pinBtn   = QRectF(L.fullBtn.x() - 4 * s - 36 * s, btnY, 36 * s, btnH);
        L.themeBtn = QRectF(L.pinBtn.x() - 8 * s - 52 * s, btnY, 52 * s, btnH);
        L.helpBtn  = QRectF(L.themeBtn.x() - 6 * s - 62 * s, btnY, 62 * s, btnH);
        L.langBtn  = QRectF(L.helpBtn.x() - 6 * s - 44 * s, btnY, 44 * s, btnH);

        qreal segW = 284 * s, segH = 36 * s;
        L.modeSeg = QRectF((w - segW) / 2, L.titleH + 8 * s, segW, segH);
        L.modeSwBtn = QRectF(L.modeSeg.x() + 3 * s, L.modeSeg.y() + 3 * s,
                             segW / 2 - 4 * s, segH - 6 * s);
        L.modeTimerBtn = QRectF(L.modeSeg.x() + segW / 2 + 1 * s, L.modeSeg.y() + 3 * s,
                                segW / 2 - 4 * s, segH - 6 * s);

        qreal ringD = std::max(std::min(w - 120 * s, 272 * s), 190 * s);
        qreal ringTop = L.titleH + 58 * s;
        L.ring = QRectF((w - ringD) / 2, ringTop, ringD, ringD);

        qreal btnsY = ringTop + ringD + 24 * s, bh = 44 * s;
        qreal mainW = 142 * s, sideW = 98 * s, gap = 10 * s;
        qreal x = (w - (sideW * 2 + mainW + gap * 2)) / 2;
        L.lapBtn = QRectF(x, btnsY, sideW, bh);
        L.mainBtn = QRectF(x + sideW + gap, btnsY, mainW, bh);
        L.restartBtn = QRectF(x + sideW + gap + mainW + gap, btnsY, sideW, bh);

        qreal linksY = btnsY + bh + 8 * s, linkW = 104 * s, linkH = 26 * s;
        qreal lx = (w - linkW * 3) / 2;
        L.resetLink = QRectF(lx, linksY, linkW, linkH);
        L.copyLink = QRectF(lx + linkW, linksY, linkW, linkH);
        L.exportLink = QRectF(lx + linkW * 2, linksY, linkW, linkH);

        qreal cardTop = linksY + linkH + 14 * s;
        qreal cardBottom = h - 48 * s;
        L.lapsCard = QRectF(L.pad, cardTop, w - L.pad * 2,
                            std::max(cardBottom - cardTop, 60 * s));
        L.clearLapsBtn = QRectF(L.lapsCard.right() - 76 * s, cardTop + 8 * s,
                                64 * s, 24 * s);
        L.githubLink = QRectF(w - L.pad - 112 * s, h - 34 * s, 112 * s, 24 * s);

        qreal fieldW = 76 * s, fieldH = 54 * s, colonW = 18 * s;
        qreal fx = (w - (fieldW * 3 + colonW * 2)) / 2;
        qreal fy = L.lapsCard.y() + (L.lapsCard.height() - fieldH - 24 * s) / 2;
        for (int i = 0; i < 3; ++i)
            L.fieldRect[i] = QRectF(fx + i * (fieldW + colonW), fy, fieldW, fieldH);

        qreal helpW = std::min(384 * s, w - 40 * s);
        qreal helpH = std::min(520 * s, h - 40 * s);
        L.helpCard = QRectF((w - helpW) / 2, (h - helpH) / 2, helpW, helpH);
        L.helpCloseBtn = QRectF(L.helpCard.right() - 44 * s, L.helpCard.y() + 10 * s,
                                34 * s, 30 * s);
        return L;
    }

    int hitButton(const Layout& L, const QPointF& p) const {
        auto in = [&](const QRectF& r) { return r.contains(p); };
        if (m_helpOpen) {
            if (in(L.helpCloseBtn)) return BTN_HELP_CLOSE;
            if (in(L.helpBtn)) return BTN_HELP;
            return BTN_NONE;
        }
        if (in(L.helpBtn)) return BTN_HELP;
        if (in(L.langBtn)) return BTN_LANG;
        if (in(L.closeBtn)) return BTN_CLOSE;
        if (in(L.fullBtn)) return BTN_FULL;
        if (in(L.pinBtn)) return BTN_PIN;
        if (in(L.themeBtn)) return BTN_THEME;
        if (in(L.modeSwBtn)) return BTN_MODE_SW;
        if (in(L.modeTimerBtn)) return BTN_MODE_TIMER;
        if (in(L.mainBtn)) return BTN_MAIN;
        if (in(L.lapBtn)) return m_mode == MODE_TIMER ? BTN_RESET : BTN_LAP;
        if (in(L.restartBtn)) return BTN_RESTART;
        if (m_mode == MODE_TIMER) {
            for (int i = 0; i < 3; ++i)
                if (in(L.fieldRect[i])) return BTN_FIELD_H + i;
            if (in(L.resetLink)) return BTN_ALARM_TOGGLE;
            if (in(L.copyLink)) return BTN_TEST_SOUND;
            if (in(L.exportLink)) return BTN_COPY;
        } else {
            if (in(L.resetLink)) return BTN_RESET;
            if (in(L.copyLink)) return BTN_COPY;
            if (in(L.exportLink)) return BTN_EXPORT;
            if (!m_laps.empty() && in(L.clearLapsBtn)) return BTN_CLEAR_LAPS;
        }
        if (in(L.githubLink)) return BTN_GITHUB;
        return BTN_NONE;
    }
    bool buttonEnabled(int id) const {
        switch (id) {
            case BTN_LAP: return m_running;
            case BTN_RESET:
                if (m_mode == MODE_TIMER)
                    return m_alarmRinging || m_timerFinished ||
                           timerRemainingMs() != m_timerDurationMs;
                return elapsedMs() > 0 || !m_laps.empty();
            case BTN_EXPORT: return !m_laps.empty();
            case BTN_COPY:
                return m_mode == MODE_TIMER ? timerRemainingMs() > 0
                                            : elapsedMs() > 0;
            case BTN_FIELD_H: case BTN_FIELD_M: case BTN_FIELD_S:
                return !m_timerRunning && !m_alarmRinging;
            case BTN_MAIN:
                return m_mode == MODE_TIMER
                           ? (m_alarmRinging || m_timerDurationMs > 0) : true;
            default: return true;
        }
    }
    QString T(const char* en, const char* pt) const {
        return QString::fromUtf8(m_pt ? pt : en);
    }

    // -------------------------------------------------------------- paint --
    static QFont font(qreal px, bool semibold) {
        QFont f;
        f.setPixelSize(int(px));
        f.setWeight(semibold ? QFont::DemiBold : QFont::Normal);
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

    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setRenderHint(QPainter::TextAntialiasing);
        qreal s = scale(), w = width(), h = height();
        Palette pal = GetPalette(m_dark);
        Layout L = computeLayout();
        qint64 elapsed = elapsedMs(), timerLeft = timerRemainingMs();
        qint64 displayMs = m_mode == MODE_TIMER ? timerLeft : elapsed;

        g.fillRect(rect(), pal.bg);
        g.setPen(Qt::NoPen);
        g.setBrush(pal.dot);
        for (qreal y = 24 * s; y < h; y += 24 * s)
            for (qreal x = 24 * s; x < w; x += 24 * s)
                g.drawEllipse(QPointF(x, y), 1.1 * s, 1.1 * s);

        QFont fTitle = font(13 * s, true), fSmall = font(11 * s, false);
        QFont fSmallSemi = font(11 * s, true), fBtn = font(14 * s, true);
        QFont fTime = font(46 * s, true), fCentis = font(22 * s, false);
        QFont fRow = font(13.5 * s, false), fRowSemi = font(13.5 * s, true);
        QFont fField = font(27 * s, true);

        // header: own mini-stopwatch icon + title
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
            textIn(g, QStringLiteral("Study Timer"), fTitle, pal.text,
                   QRectF(tx + 24 * s, 0, 160 * s, L.titleH), Qt::AlignLeft);
        }
        // language + help
        if (m_hover == BTN_LANG) fillRound(g, L.langBtn, 7 * s, pal.hoverBg);
        textIn(g, m_pt ? QStringLiteral("PT") : QStringLiteral("EN"), fBtn,
               m_hover == BTN_LANG ? pal.text : pal.secondary, L.langBtn);
        if (m_hover == BTN_HELP || m_helpOpen)
            fillRound(g, L.helpBtn, 7 * s, pal.hoverBg);
        textIn(g, T("Help", "Ajuda"), fBtn,
               (m_hover == BTN_HELP || m_helpOpen) ? pal.text : pal.secondary,
               L.helpBtn);
        // theme pill (sun/moon)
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
        // pin + fullscreen icons
        auto iconBtn = [&](const QRectF& r, int id) {
            if (m_hover == id)
                fillRound(g, r, 7 * s,
                          id == BTN_CLOSE ? QColor(232, 17, 35) : pal.hoverBg);
            QPointF c = r.center();
            QColor fg = (id == BTN_CLOSE && m_hover == id) ? QColor(255, 255, 255)
                                                           : pal.secondary;
            QPen pen(fg, 1.6 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            if (id == BTN_PIN) {
                QPolygonF pts;
                pts << c + QPointF(-5, -7) * s << c + QPointF(5, -7) * s
                    << c + QPointF(2.5, 1) * s << c + QPointF(6, 4) * s
                    << c + QPointF(-6, 4) * s;
                if (m_alwaysTop) {
                    g.setPen(Qt::NoPen); g.setBrush(pal.text);
                    g.drawPolygon(pts);
                } else {
                    g.setPen(pen); g.setBrush(Qt::NoBrush);
                    g.drawPolygon(pts);
                }
                g.setPen(m_alwaysTop ? QPen(pal.text, 1.6 * s) : pen);
                g.drawLine(c + QPointF(0, 4 * s), c + QPointF(0, 8 * s));
            } else if (id == BTN_CLOSE) {
                g.setPen(pen);
                qreal a = 5.5 * s;
                g.drawLine(c + QPointF(-a, -a), c + QPointF(a, a));
                g.drawLine(c + QPointF(a, -a), c + QPointF(-a, a));
            } else {
                g.setPen(pen); g.setBrush(Qt::NoBrush);
                qreal a = 6.5 * s, b = 2.5 * s, in = isFullScreen() ? 2 * s : 0;
                const QPointF corners[4][3] = {
                    {c + QPointF(-a, -b - in), c + QPointF(-a, -a), c + QPointF(-b - in, -a)},
                    {c + QPointF(b + in, -a), c + QPointF(a, -a), c + QPointF(a, -b - in)},
                    {c + QPointF(a, b + in), c + QPointF(a, a), c + QPointF(b + in, a)},
                    {c + QPointF(-b - in, a), c + QPointF(-a, a), c + QPointF(-a, b + in)},
                };
                for (auto& corner : corners) g.drawPolyline(corner, 3);
            }
        };
        iconBtn(L.pinBtn, BTN_PIN);
        iconBtn(L.fullBtn, BTN_FULL);
        iconBtn(L.closeBtn, BTN_CLOSE);

        // mode selector
        fillRound(g, L.modeSeg, L.modeSeg.height() / 2, pal.surface);
        strokeRound(g, L.modeSeg, L.modeSeg.height() / 2, pal.border);
        auto segBtn = [&](const QRectF& r, int id, const QString& label, bool sel) {
            if (sel) fillRound(g, r, r.height() / 2, pal.primaryBg);
            else if (m_hover == id) fillRound(g, r, r.height() / 2, pal.hoverBg);
            textIn(g, label, fBtn, sel ? pal.primaryText : pal.secondary, r);
        };
        segBtn(L.modeSwBtn, BTN_MODE_SW, T("Stopwatch", "Cronômetro"),
               m_mode == MODE_STOPWATCH);
        segBtn(L.modeTimerBtn, BTN_MODE_TIMER, T("Timer", "Temporizador"),
               m_mode == MODE_TIMER);

        // progress ring
        {
            qreal penW = 6 * s;
            QRectF ring = L.ring.adjusted(penW, penW, -penW, -penW);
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

        // status + time
        {
            QPointF c = L.ring.center();
            QString status;
            QColor statusColor = pal.secondary;
            if (m_mode == MODE_TIMER) {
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
            qreal mainW = textWidth(g, main, fTime);
            qreal centisW = textWidth(g, centis, fCentis);
            qreal tx = c.x() - (mainW + centisW) / 2, ty = c.y() - 30 * s;
            textIn(g, main, fTime, pal.text,
                   QRectF(tx, ty, mainW + 2, 60 * s), Qt::AlignLeft);
            textIn(g, centis, fCentis, pal.tertiary,
                   QRectF(tx + mainW, ty + 22 * s, centisW + 2, 34 * s),
                   Qt::AlignLeft);

            QString sub;
            if (m_mode == MODE_TIMER && m_timerRunning) {
                QTime end = QTime::currentTime().addSecs(int(timerLeft / 1000));
                sub = T("Ends at ", "Termina às ") + end.toString("HH:mm");
            } else if (m_mode == MODE_STOPWATCH && !m_laps.empty()) {
                sub = T("Current lap  ", "Volta atual  ") +
                      FormatFull(elapsed - m_laps.back());
            }
            textIn(g, sub, fSmall, pal.secondary,
                   QRectF(c.x() - 150 * s, c.y() + 36 * s, 300 * s, 20 * s));
        }

        // main buttons
        auto drawButton = [&](const QRectF& r, int id, const QString& label,
                              bool primary) {
            bool enabled = buttonEnabled(id);
            bool hov = m_hover == id && enabled;
            QRectF rr = r;
            if (m_pressed == id && enabled) rr.translate(0, 1 * s);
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
            fillRound(g, rr, 8 * s, fill);
            if (!primary) strokeRound(g, rr, 8 * s, pal.border);
            qreal iconSpace = id == BTN_MAIN ? 22 * s : 0;
            qreal labelW = textWidth(g, label, fBtn);
            qreal gx = rr.x() + (rr.width() - iconSpace - labelW) / 2;
            if (id == BTN_MAIN) {
                QPointF ic(gx + 7 * s, rr.center().y());
                g.setPen(Qt::NoPen); g.setBrush(fg);
                bool running = m_mode == MODE_TIMER ? m_timerRunning : m_running;
                if (m_alarmRinging && m_mode == MODE_TIMER) {
                    g.drawRect(QRectF(ic.x() - 5.5 * s, ic.y() - 5.5 * s,
                                      11 * s, 11 * s));
                } else if (running) {
                    g.drawRect(QRectF(ic.x() - 5 * s, ic.y() - 6 * s, 3.6 * s, 12 * s));
                    g.drawRect(QRectF(ic.x() + 1.4 * s, ic.y() - 6 * s, 3.6 * s, 12 * s));
                } else {
                    QPolygonF tri;
                    tri << ic + QPointF(-4, -6.5) * s << ic + QPointF(-4, 6.5) * s
                        << ic + QPointF(7, 0) * s;
                    g.drawPolygon(tri);
                }
            }
            textIn(g, label, fBtn, fg,
                   QRectF(gx + iconSpace, rr.y(), labelW + 4, rr.height()),
                   Qt::AlignLeft);
        };
        if (m_mode == MODE_TIMER) {
            drawButton(L.lapBtn, BTN_RESET, T("Reset", "Zerar"), false);
            QString mainLabel = m_alarmRinging ? T("Stop alarm", "Parar alarme")
                : m_timerRunning ? T("Pause", "Pausar")
                : (m_timerFinished || timerLeft != m_timerDurationMs)
                      ? T("Resume", "Continuar") : T("Start", "Iniciar");
            if (m_timerFinished && !m_alarmRinging) mainLabel = T("Again", "De novo");
            drawButton(L.mainBtn, BTN_MAIN, mainLabel, true);
        } else {
            drawButton(L.lapBtn, BTN_LAP, T("Lap", "Volta"), false);
            drawButton(L.mainBtn, BTN_MAIN,
                       m_running ? T("Pause", "Pausar")
                                 : (elapsed > 0 ? T("Resume", "Continuar")
                                                : T("Start", "Iniciar")), true);
        }
        drawButton(L.restartBtn, BTN_RESTART, T("Restart", "Reiniciar"), false);

        // secondary links
        auto drawLink = [&](const QRectF& r, int id, const QString& label) {
            bool enabled = buttonEnabled(id);
            bool hov = m_hover == id && enabled;
            QColor fg = !enabled ? QColor(pal.tertiary.red(), pal.tertiary.green(),
                                          pal.tertiary.blue(), 90)
                                 : (hov ? pal.text : pal.secondary);
            textIn(g, label, fSmall, fg, r);
            if (hov) {
                qreal lw = textWidth(g, label, fSmall);
                g.setPen(QPen(pal.text, 1));
                qreal y = r.center().y() + 9 * s;
                g.drawLine(QPointF(r.center().x() - lw / 2, y),
                           QPointF(r.center().x() + lw / 2, y));
            }
        };
        if (m_mode == MODE_TIMER) {
            drawLink(L.resetLink, BTN_ALARM_TOGGLE,
                     m_alarmOn ? T("Alarm: on", "Alarme: ligado")
                               : T("Alarm: off", "Alarme: desligado"));
            drawLink(L.copyLink, BTN_TEST_SOUND, T("Test sound", "Testar som"));
            drawLink(L.exportLink, BTN_COPY, T("Copy time", "Copiar tempo"));
        } else {
            drawLink(L.resetLink, BTN_RESET, T("Reset", "Zerar"));
            drawLink(L.copyLink, BTN_COPY, T("Copy time", "Copiar tempo"));
            drawLink(L.exportLink, BTN_EXPORT, T("Export CSV", "Exportar CSV"));
        }

        // bottom card
        if (m_mode == MODE_TIMER) {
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
            qreal headerH = 40 * s;
            textIn(g, T("LAPS", "VOLTAS"), fSmallSemi, pal.secondary,
                   QRectF(L.lapsCard.x() + 16 * s, L.lapsCard.y(), 90 * s, headerH),
                   Qt::AlignLeft);
            if (!m_laps.empty()) {
                QRectF pill(L.lapsCard.x() + 76 * s, L.lapsCard.y() + 10 * s,
                            30 * s, 20 * s);
                fillRound(g, pill, 10 * s, pal.hoverBg);
                strokeRound(g, pill, 10 * s, pal.border);
                textIn(g, QString::number(m_laps.size()), fSmallSemi,
                       pal.secondary, pill);
                textIn(g, T("Clear", "Limpar"), fSmall,
                       m_hover == BTN_CLEAR_LAPS ? pal.text : pal.secondary,
                       L.clearLapsBtn, Qt::AlignRight);
            }
            g.setPen(QPen(pal.border, 1));
            qreal rowsTop = L.lapsCard.y() + headerH;
            g.drawLine(QPointF(L.lapsCard.x() + 1, rowsTop),
                       QPointF(L.lapsCard.right() - 1, rowsTop));
            qreal rowsH = L.lapsCard.height() - headerH, rowH = 38 * s;
            if (m_laps.empty()) {
                textIn(g, T("No laps recorded yet.", "Nenhuma volta registrada ainda."),
                       fRow, pal.tertiary,
                       QRectF(L.lapsCard.x(), rowsTop, L.lapsCard.width(), rowsH));
            } else {
                int bestIdx = -1, worstIdx = -1;
                if (m_laps.size() >= 2) {
                    qint64 best = LLONG_MAX, worst = LLONG_MIN;
                    for (size_t i = 0; i < m_laps.size(); ++i) {
                        qint64 d = m_laps[i] - (i ? m_laps[i - 1] : 0);
                        if (d < best) { best = d; bestIdx = int(i); }
                        if (d > worst) { worst = d; worstIdx = int(i); }
                    }
                }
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
                    QColor lapColor = pal.text;
                    QString tag;
                    if (i == bestIdx) { lapColor = pal.green; tag = T("best", "melhor"); }
                    else if (i == worstIdx) { lapColor = pal.red; tag = T("worst", "pior"); }
                    textIn(g, FormatFull(lapMs), fRowSemi, lapColor,
                           QRectF(L.lapsCard.x() + 70 * s, y, 130 * s, rowH),
                           Qt::AlignLeft);
                    if (!tag.isEmpty())
                        textIn(g, tag, fSmall, lapColor,
                               QRectF(L.lapsCard.x() + 196 * s, y, 60 * s, rowH),
                               Qt::AlignLeft);
                    textIn(g, FormatFull(m_laps[i]), fRow, pal.secondary,
                           QRectF(L.lapsCard.right() - 126 * s, y, 110 * s, rowH),
                           Qt::AlignRight);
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

        // footer
        textIn(g, QString::fromUtf8("© Luiz Felipe Ribeiro"), fSmall, pal.tertiary,
               QRectF(L.pad, h - 34 * s, 200 * s, 24 * s), Qt::AlignLeft);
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

        if (m_helpOpen) paintHelp(g, L, pal, s, fBtn, fSmallSemi, fRow, fRowSemi);
        if (m_alarmRinging && m_flashPhase) {
            g.setPen(QPen(pal.red, 3));
            g.setBrush(Qt::NoBrush);
            g.drawRect(QRectF(1.5, 1.5, w - 3, h - 3));
        }
    }

    void paintHelp(QPainter& g, const Layout& L, const Palette& pal, qreal s,
                   const QFont& fBtn, const QFont& fSmallSemi,
                   const QFont& fRow, const QFont& fRowSemi) {
        g.fillRect(rect(), QColor(0, 0, 0, 165));
        fillRound(g, L.helpCard, 16 * s, pal.surface);
        strokeRound(g, L.helpCard, 16 * s, pal.border);
        qreal hx = L.helpCard.x() + 24 * s, hw = L.helpCard.width() - 48 * s;
        qreal y = L.helpCard.y() + 16 * s;
        textIn(g, T("Help", "Ajuda"), fBtn, pal.text,
               QRectF(hx, y, 120 * s, 30 * s), Qt::AlignLeft);
        if (m_hover == BTN_HELP_CLOSE)
            fillRound(g, L.helpCloseBtn, 7 * s, pal.hoverBg);
        QPointF c = L.helpCloseBtn.center();
        g.setPen(QPen(pal.secondary, 1.6 * s, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(c + QPointF(-5, -5) * s, c + QPointF(5, 5) * s);
        g.drawLine(c + QPointF(5, -5) * s, c + QPointF(-5, 5) * s);
        y += 44 * s;
        struct Row { QString key, action; };
        struct Section { QString title; std::vector<Row> rows; };
        std::vector<Section> sections = {
            {T("STOPWATCH", "CRONÔMETRO"), {
                {T("Space", "Espaço"), T("Start / pause", "Iniciar / pausar")},
                {"L", T("Record lap", "Marcar volta")},
                {"R", T("Restart", "Reiniciar")},
                {"Delete", T("Reset", "Zerar")},
                {"Ctrl + C", T("Copy the time", "Copiar o tempo")},
            }},
            {T("TIMER", "TEMPORIZADOR"), {
                {T("Space / Enter", "Espaço / Enter"),
                 T("Start / pause / stop the alarm", "Iniciar / pausar / parar o alarme")},
                {QString::fromUtf8("0–9"),
                 T("Type the duration in the fields", "Digitar a duração nos campos")},
                {QString::fromUtf8("Tab / ← →"), T("Switch field", "Trocar de campo")},
                {T("↑ ↓ / wheel", "↑ ↓ / roda"),
                 T("Adjust the selected field", "Ajustar o campo selecionado")},
                {"R", T("Restart the countdown", "Reiniciar a contagem")},
                {"Delete", T("Reset", "Zerar")},
            }},
            {T("GENERAL", "GERAL"), {
                {"T", T("Light / dark theme", "Tema claro / escuro")},
                {"F11", T("Fullscreen", "Tela cheia")},
                {"Esc", T("Exit fullscreen / close help",
                          "Sair da tela cheia / fechar a ajuda")},
                {T("Double click", "Duplo clique"),
                 T("Fullscreen (on the clock or the bar)",
                   "Tela cheia (no relógio ou na barra)")},
            }},
        };
        for (const Section& section : sections) {
            textIn(g, section.title, fSmallSemi, pal.tertiary,
                   QRectF(hx, y, hw, 20 * s), Qt::AlignLeft);
            y += 24 * s;
            for (const Row& row : section.rows) {
                textIn(g, row.key, fRowSemi, pal.text,
                       QRectF(hx, y, 128 * s, 22 * s), Qt::AlignLeft);
                textIn(g, row.action, fRow, pal.secondary,
                       QRectF(hx + 132 * s, y, hw - 132 * s, 22 * s),
                       Qt::AlignLeft);
                y += 23 * s;
            }
            y += 12 * s;
        }
    }

    // -------------------------------------------------------------- state --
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
        m_lastSaveMs = EpochMs();
        QSaveFile f(stateDir() + "/state.txt");
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return;
        QString out;
        out += QString("dark=%1\n").arg(m_dark ? 1 : 0);
        out += QString("lang=%1\n").arg(m_pt ? "pt" : "en");
        out += QString("top=%1\n").arg(m_alwaysTop ? 1 : 0);
        out += QString("running=%1\n").arg(m_running ? 1 : 0);
        out += QString("elapsed=%1\n").arg(elapsedMs());
        out += QString("savedAt=%1\n").arg(EpochMs());
        QSize sz = isFullScreen() ? m_preFullSize : size();
        out += QString("win=%1,%2\n").arg(sz.width()).arg(sz.height());
        out += QString("mode=%1\n").arg(m_mode);
        out += QString("timerDuration=%1\n").arg(m_timerDurationMs);
        out += QString("timerRemaining=%1\n").arg(timerRemainingMs());
        out += QString("timerRunning=%1\n").arg(m_timerRunning ? 1 : 0);
        out += QString("timerFinished=%1\n").arg(m_timerFinished ? 1 : 0);
        out += QString("alarmOn=%1\n").arg(m_alarmOn ? 1 : 0);
        out += "laps=";
        for (size_t i = 0; i < m_laps.size(); ++i) {
            if (i) out += ",";
            out += QString::number(m_laps[i]);
        }
        out += "\n";
        f.write(out.toUtf8());
        f.commit();  // atomic: never corrupts state mid-write
    }
    void loadState() {
        QFile f(stateDir() + "/state.txt");
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;
        qint64 elapsed = 0, savedAt = 0;
        bool wasRunning = false, timerWasRunning = false;
        while (!f.atEnd()) {
            QString line = QString::fromUtf8(f.readLine()).trimmed();
            int eq = line.indexOf('=');
            if (eq < 0) continue;
            QString key = line.left(eq), val = line.mid(eq + 1);
            if (key == "dark") m_dark = val.toInt() != 0;
            else if (key == "lang") m_pt = val == "pt";
            else if (key == "top") m_alwaysTop = val.toInt() != 0;
            else if (key == "running") wasRunning = val.toInt() != 0;
            else if (key == "elapsed") elapsed = val.toLongLong();
            else if (key == "savedAt") savedAt = val.toLongLong();
            else if (key == "mode") m_mode = val.toInt() == 1 ? MODE_TIMER : MODE_STOPWATCH;
            else if (key == "timerDuration") m_timerDurationMs = val.toLongLong();
            else if (key == "timerRemaining") m_timerRemainingMs = val.toLongLong();
            else if (key == "timerRunning") timerWasRunning = val.toInt() != 0;
            else if (key == "timerFinished") m_timerFinished = val.toInt() != 0;
            else if (key == "alarmOn") m_alarmOn = val.toInt() != 0;
            else if (key == "laps" && !val.isEmpty()) {
                for (const QString& item : val.split(','))
                    if (!item.isEmpty()) m_laps.push_back(item.toLongLong());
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
        if (wasRunning && savedAt > 0) {
            qint64 extra = EpochMs() - savedAt;  // keeps counting while closed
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
        if (m_alwaysTop) setWindowFlag(Qt::WindowStaysOnTopHint, true);
    }

    // -------------------------------------------------------------- alarm --
    void ensureSound() {
        if (m_sound) return;
        QString cache = QStandardPaths::writableLocation(
            QStandardPaths::CacheLocation);
        QDir().mkpath(cache);
        QString path = cache + "/alarm.wav";
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(BuildAlarmWav());
            f.close();
        }
        m_sound = new QSoundEffect(this);
        m_sound->setSource(QUrl::fromLocalFile(path));
        m_sound->setVolume(0.9);
    }
    void startAlarmSound(bool loop) {
        ensureSound();
        if (m_sound->isPlaying()) return;
        m_sound->setLoopCount(loop ? QSoundEffect::Infinite : 1);
        m_sound->play();
        if (loop) m_alarmLimit->start(5 * 60 * 1000);
    }
    void stopAlarmSound() {
        if (m_sound) m_sound->stop();
        m_alarmLimit->stop();
    }
    void stopAlarm() {
        m_alarmRinging = false;
        stopAlarmSound();
        refreshTimer();
    }
    void finishTimer() {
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
        showNormal();
        raise();
        activateWindow();
        refreshTimer();
        saveState();
        update();
    }

    // ------------------------------------------------------------ actions --
    void refreshTimer() {
        if (m_running || m_timerRunning || m_alarmRinging) m_tick->start();
        else m_tick->stop();
    }
    void onTick() {
        if (m_timerRunning && timerRemainingMs() <= 0) { finishTimer(); return; }
        if (m_alarmRinging && EpochMs() - m_lastFlashMs > 500) {
            m_lastFlashMs = EpochMs();
            m_flashPhase = !m_flashPhase;
        }
        if ((m_running || m_timerRunning) && EpochMs() - m_lastSaveMs > 1000)
            saveState();
        update();
    }
    void setMode(int mode) { m_mode = mode; saveState(); update(); }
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
        if (m_mode == MODE_TIMER) {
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
        refreshTimer();
        saveState();
        update();
    }
    void addLap() {
        if (!m_running) return;
        m_laps.push_back(elapsedMs());
        m_scrollPx = 0;
        saveState();
        update();
    }
    void restart() {
        if (m_mode == MODE_TIMER) {
            stopAlarm();
            m_timerFinished = false;
            m_timerRemainingMs = m_timerDurationMs;
            m_timerSteadyStart = Clock::now();
            m_timerRunning = m_timerDurationMs > 0;
        } else {
            m_accumMs = 0;
            m_laps.clear();
            m_scrollPx = 0;
            m_steadyStart = Clock::now();
            m_running = true;
        }
        refreshTimer();
        saveState();
        update();
    }
    void resetAll() {
        if (m_mode == MODE_TIMER) {
            stopAlarm();
            m_timerRunning = false;
            m_timerFinished = false;
            m_timerRemainingMs = m_timerDurationMs;
        } else {
            m_running = false;
            m_accumMs = 0;
            m_laps.clear();
            m_scrollPx = 0;
        }
        refreshTimer();
        saveState();
        update();
    }
    void copyTime() {
        QGuiApplication::clipboard()->setText(
            FormatFull(m_mode == MODE_TIMER ? timerRemainingMs() : elapsedMs()));
    }
    void exportCsv() {
        if (m_laps.empty()) return;
        QString name = m_pt ? "voltas.csv" : "laps.csv";
        QString filter = m_pt
            ? QString::fromUtf8("Arquivo CSV (*.csv);;Todos os arquivos (*)")
            : QStringLiteral("CSV file (*.csv);;All files (*)");
        QString path = QFileDialog::getSaveFileName(this, QString(), name, filter);
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
        f.write("\xEF\xBB\xBF");  // BOM so Excel opens accents correctly
        f.write(m_pt ? "Volta;Tempo da volta;Tempo total\n"
                     : "Lap;Lap time;Total time\n");
        for (size_t i = 0; i < m_laps.size(); ++i) {
            qint64 lapMs = m_laps[i] - (i ? m_laps[i - 1] : 0);
            f.write(QString("%1;%2;%3\n").arg(i + 1)
                        .arg(FormatFull(lapMs), FormatFull(m_laps[i]))
                        .toUtf8());
        }
    }
    void toggleFullscreen() {
        if (isFullScreen()) {
            showNormal();
            if (m_preFullSize.isValid()) resize(m_preFullSize);
        } else {
            m_preFullSize = size();
            showFullScreen();
        }
        saveState();
        update();
    }
    void doButton(int id) {
        switch (id) {
            case BTN_HELP: m_helpOpen = !m_helpOpen; update(); break;
            case BTN_HELP_CLOSE: m_helpOpen = false; update(); break;
            case BTN_MODE_SW: setMode(MODE_STOPWATCH); break;
            case BTN_MODE_TIMER: setMode(MODE_TIMER); break;
            case BTN_FIELD_H: case BTN_FIELD_M: case BTN_FIELD_S:
                m_selectedField = id - BTN_FIELD_H;
                m_fieldFresh = true;
                update();
                break;
            case BTN_ALARM_TOGGLE:
                m_alarmOn = !m_alarmOn;
                if (!m_alarmOn && m_alarmRinging) stopAlarm();
                saveState(); update();
                break;
            case BTN_TEST_SOUND: startAlarmSound(false); break;
            case BTN_MAIN: toggleStartPause(); break;
            case BTN_LAP: addLap(); break;
            case BTN_RESTART: restart(); break;
            case BTN_RESET: resetAll(); break;
            case BTN_COPY: copyTime(); break;
            case BTN_EXPORT: exportCsv(); break;
            case BTN_CLEAR_LAPS:
                m_laps.clear(); m_scrollPx = 0; saveState(); update();
                break;
            case BTN_LANG: m_pt = !m_pt; saveState(); update(); break;
            case BTN_THEME: m_dark = !m_dark; saveState(); update(); break;
            case BTN_PIN: {
                m_alwaysTop = !m_alwaysTop;
                bool wasVisible = isVisible();
                setWindowFlag(Qt::WindowStaysOnTopHint, m_alwaysTop);
                if (wasVisible) show();
                saveState(); update();
                break;
            }
            case BTN_FULL: toggleFullscreen(); break;
            case BTN_CLOSE: close(); break;
            case BTN_GITHUB:
                QDesktopServices::openUrl(
                    QUrl(QStringLiteral("https://github.com/Felpscripter")));
                break;
            default: break;
        }
    }

    // -------------------------------------------------------------- input --
    void mouseMoveEvent(QMouseEvent* e) override {
        int hit = hitButton(computeLayout(), e->position());
        if (hit != m_hover) { m_hover = hit; update(); }
        setCursor(hit != BTN_NONE && buttonEnabled(hit) ? Qt::PointingHandCursor
                                                         : Qt::ArrowCursor);
    }
    void leaveEvent(QEvent*) override {
        if (m_hover != BTN_NONE) { m_hover = BTN_NONE; update(); }
    }
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() != Qt::LeftButton) return;
        Layout L = computeLayout();
        if (m_helpOpen && !L.helpCard.contains(e->position()) &&
            !L.helpBtn.contains(e->position())) {
            m_helpOpen = false;
            update();
            return;
        }
        int hit = hitButton(L, e->position());
        if (hit != BTN_NONE && buttonEnabled(hit)) {
            m_pressed = hit;
            update();
        }
        setFocus();
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() != Qt::LeftButton) return;
        int hit = hitButton(computeLayout(), e->position());
        int pressed = m_pressed;
        m_pressed = BTN_NONE;
        update();
        if (pressed != BTN_NONE && hit == pressed && buttonEnabled(pressed))
            doButton(pressed);
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override {
        Layout L = computeLayout();
        if (L.ring.contains(e->position()) ||
            e->position().y() < L.titleH)
            toggleFullscreen();
    }
    void wheelEvent(QWheelEvent* e) override {
        if (m_helpOpen) return;
        int delta = e->angleDelta().y();
        if (delta == 0) return;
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
        update();
    }
    void keyPressEvent(QKeyEvent* e) override {
        if (e->isAutoRepeat()) return;
        if (m_helpOpen) {
            if (e->key() == Qt::Key_Escape) { m_helpOpen = false; update(); }
            else if (e->key() == Qt::Key_F11) toggleFullscreen();
            return;
        }
        bool ctrl = e->modifiers() & Qt::ControlModifier;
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
            case Qt::Key_F11: toggleFullscreen(); break;
            case Qt::Key_Escape: if (isFullScreen()) toggleFullscreen(); break;
            case Qt::Key_Delete: resetAll(); break;
            case Qt::Key_C: if (ctrl) copyTime(); break;
            default: QWidget::keyPressEvent(e); break;
        }
    }

private:
    bool m_demo = false;
    bool m_dark = true, m_pt = false, m_alwaysTop = false;
    bool m_running = false;
    qint64 m_accumMs = 0;
    Clock::time_point m_steadyStart;
    std::vector<qint64> m_laps;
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
    bool m_helpOpen = false;
    int m_hover = BTN_NONE, m_pressed = BTN_NONE;
    QSize m_savedSize, m_preFullSize;
    bool m_hasSavedSize = false;
    QTimer* m_tick = nullptr;
    QTimer* m_alarmLimit = nullptr;
    QSoundEffect* m_sound = nullptr;
};

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("study-timer"));
    QApplication::setApplicationDisplayName(QStringLiteral("Study Timer"));
    QApplication::setOrganizationName(QStringLiteral("Felpscripter"));
    QApplication::setApplicationVersion(QStringLiteral("1.5.1"));

    QStringList args = app.arguments();
    int shotIdx = args.indexOf(QStringLiteral("--screenshot"));
    if (shotIdx >= 0 && shotIdx + 2 < args.size()) {
        // --screenshot <stopwatch|timer> <path.png>
        StudyTimer w(true);
        w.setDemoMode(args[shotIdx + 1] == "timer" ? MODE_TIMER : MODE_STOPWATCH);
        w.show();
        app.processEvents();
        bool ok = w.grab().save(args[shotIdx + 2]);
        return ok ? 0 : 1;
    }

    StudyTimer w;
    w.show();
    return app.exec();
}
