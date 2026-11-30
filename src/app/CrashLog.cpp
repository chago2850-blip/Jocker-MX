// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "CrashLog.h"

#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMutex>
#include <QSysInfo>
#include <QUrl>
#include <QUrlQuery>
#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <ctime>

#if defined(Q_OS_WIN)
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <unistd.h>
#if (defined(__GLIBC__) || defined(Q_OS_MACOS)) && !defined(Q_OS_ANDROID)
#include <execinfo.h>
#define JX_HAVE_BACKTRACE 1
#endif
#endif

namespace jx {

namespace {
QString g_dataDir, g_version;
QMutex g_logMutex;
QFile* g_log = nullptr;
QtMessageHandler g_prevHandler = nullptr;

// Últimos mensajes en memoria fija (se pueden escribir desde el manejador de señales sin reservar memoria)
constexpr int kRingLines = 40, kLineLen = 240;
char g_ring[kRingLines][kLineLen];
std::atomic<int> g_ringNext{0};
char g_crashDir[1024];
char g_header[512];
std::atomic<bool> g_inCrash{false};

void ringPush(const QByteArray& line) {
    const int i = g_ringNext.fetch_add(1) % kRingLines;
    const int n = std::min<int>(int(line.size()), kLineLen - 2);
    std::memcpy(g_ring[i], line.constData(), size_t(n));
    g_ring[i][n] = '\n';
    g_ring[i][n + 1] = 0;
}

void rotateIfNeeded() {
    if (!g_log || g_log->size() < 2 * 1024 * 1024) return;
    const QString path = g_log->fileName();
    g_log->close();
    QFile::remove(path + ".1");
    QFile::rename(path, path + ".1");
    g_log->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
}

void messageHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
    static const char* names[] = {"DEBUG", "AVISO", "ERROR", "FATAL", "INFO"};
    const char* kind = names[std::clamp(int(type), 0, 4)];
    const QByteArray line = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")).toUtf8() + ' ' + kind + ' ' + msg.toUtf8();
    ringPush(line);
    {
        QMutexLocker lock(&g_logMutex);
        if (g_log && g_log->isOpen()) {
            g_log->write(line + '\n');
            g_log->flush();
            rotateIfNeeded();
        }
    }
    if (g_prevHandler) g_prevHandler(type, ctx, msg);
    else std::fprintf(stderr, "%s\n", msg.toLocal8Bit().constData());
}

// ---- escritura segura dentro del manejador de fallos (sólo llamadas async-signal-safe)
int openCrashFile() {
    char path[1200];
    std::snprintf(path, sizeof(path), "%s/fallo-%lld.txt", g_crashDir, static_cast<long long>(std::time(nullptr)));
#if defined(Q_OS_WIN)
    return _open(path, _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, _S_IREAD | _S_IWRITE);
#else
    return ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
#endif
}
void writeAll(int fd, const char* s) {
    if (fd < 0) return;
#if defined(Q_OS_WIN)
    _write(fd, s, unsigned(std::strlen(s)));
#else
    const ssize_t r = ::write(fd, s, std::strlen(s));
    (void)r;
#endif
}
void closeFd(int fd) {
    if (fd < 0) return;
#if defined(Q_OS_WIN)
    _close(fd);
#else
    ::close(fd);
#endif
}

void writeReport(const char* reason) {
    if (g_inCrash.exchange(true)) return;   // un fallo dentro del fallo: no repetir
    const int fd = openCrashFile();
    writeAll(fd, g_header);
    writeAll(fd, "Motivo: ");
    writeAll(fd, reason);
    writeAll(fd, "\n\nPila de llamadas:\n");
#ifdef JX_HAVE_BACKTRACE
    void* frames[64];
    const int n = backtrace(frames, 64);
    if (fd >= 0) backtrace_symbols_fd(frames, n, fd);
#else
    writeAll(fd, "(no disponible en este sistema)\n");
#endif
    writeAll(fd, "\nÚltimos mensajes:\n");
    const int next = g_ringNext.load();
    for (int k = std::max(0, next - kRingLines); k < next; ++k) writeAll(fd, g_ring[k % kRingLines]);
    closeFd(fd);
}

#if defined(Q_OS_WIN)
LONG WINAPI onException(EXCEPTION_POINTERS* e) {
    char reason[128];
    std::snprintf(reason, sizeof(reason), "excepción 0x%08lX en %p", e && e->ExceptionRecord ? e->ExceptionRecord->ExceptionCode : 0,
                  e && e->ExceptionRecord ? e->ExceptionRecord->ExceptionAddress : nullptr);
    writeReport(reason);
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

void onSignal(int sig) {
    const char* name = sig == SIGSEGV ? "SIGSEGV (acceso a memoria no válido)"
                     : sig == SIGABRT ? "SIGABRT (abortado)"
                     : sig == SIGFPE ? "SIGFPE (error aritmético)"
                     : sig == SIGILL ? "SIGILL (instrucción no válida)"
#ifdef SIGBUS
                     : sig == SIGBUS ? "SIGBUS (error de bus)"
#endif
                     : "señal";
    writeReport(name);
    std::signal(sig, SIG_DFL);
    std::raise(sig);
}
} // namespace

void CrashLog::install(const QString& dataDir, const QString& version) {
    g_dataDir = dataDir;
    g_version = version;
    QDir().mkpath(dataDir + "/registro");
    QDir().mkpath(crashDir());
    std::snprintf(g_crashDir, sizeof(g_crashDir), "%s", QDir::toNativeSeparators(crashDir()).toLocal8Bit().constData());
    std::snprintf(g_header, sizeof(g_header), "Jocker-MX %s se cerró inesperadamente\nSistema: %s (%s)\nQt: %s\n",
                  version.toUtf8().constData(), QSysInfo::prettyProductName().toUtf8().constData(),
                  QSysInfo::currentCpuArchitecture().toUtf8().constData(), qVersion());
    {
        QMutexLocker lock(&g_logMutex);
        if (!g_log) {
            g_log = new QFile(dataDir + "/registro/jocker-mx.log");
            g_log->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
            g_log->write("\n==== " + QDateTime::currentDateTime().toString(Qt::ISODate).toUtf8() + " Jocker-MX " + version.toUtf8() + " ====\n");
        }
    }
    g_prevHandler = qInstallMessageHandler(messageHandler);
    for (int s : {SIGSEGV, SIGABRT, SIGFPE, SIGILL}) std::signal(s, onSignal);
#ifdef SIGBUS
    std::signal(SIGBUS, onSignal);
#endif
#if defined(Q_OS_WIN)
    SetUnhandledExceptionFilter(onException);
#endif
}

QString CrashLog::crashDir() { return g_dataDir + "/fallos"; }

void CrashLog::writeCrashReportForTest(const char* reason) {
    writeReport(reason);
    g_inCrash = false;
}

CrashLog::CrashLog(QObject* parent) : QObject(parent) { rescan(); }

QString CrashLog::logPath() const { return g_dataDir + "/registro/jocker-mx.log"; }

void CrashLog::rescan() {
    const QFileInfoList files = QDir(crashDir()).entryInfoList({QStringLiteral("fallo-*.txt")}, QDir::Files, QDir::Time);
    m_path.clear();
    m_text.clear();
    if (!files.isEmpty()) {
        m_path = files.first().absoluteFilePath();
        QFile f(m_path);
        if (f.open(QIODevice::ReadOnly)) m_text = QString::fromUtf8(f.read(64 * 1024));
    }
    emit changed();
}

void CrashLog::dismiss() {
    if (m_path.isEmpty()) return;
    QString seen = m_path;
    seen.replace(QLatin1String(".txt"), QLatin1String(".visto"));
    QFile::remove(seen);
    QFile::rename(m_path, seen);
    // Conservar sólo los 10 más recientes
    const QFileInfoList old = QDir(crashDir()).entryInfoList({QStringLiteral("fallo-*.visto")}, QDir::Files, QDir::Time);
    for (int i = 10; i < old.size(); ++i) QFile::remove(old[i].absoluteFilePath());
    rescan();
}

void CrashLog::copyReport() const {
    if (auto* cb = QGuiApplication::clipboard()) cb->setText(m_text);
}

void CrashLog::openFolder() const { QDesktopServices::openUrl(QUrl::fromLocalFile(crashDir())); }

void CrashLog::reportOnGitHub() const {
    QUrl url(QStringLiteral("https://github.com/chago2850-blip/Jocker-MX/issues/new"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("title"), QStringLiteral("Fallo: ") + m_text.section('\n', 3, 3).trimmed());
    // Las URL largas fallan en algunos navegadores: el reporte completo se pega desde el portapapeles
    q.addQueryItem(QStringLiteral("body"), QStringLiteral("**Qué estaba haciendo:**\n\n\n**Reporte:**\n```\n%1\n```\n").arg(m_text.left(5000)));
    url.setQuery(q);
    QDesktopServices::openUrl(url);
}

} // namespace jx
