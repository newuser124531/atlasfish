// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/file_log.hpp"

#include "base/logging.hpp"
#include "base/src_point.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <atomic>
#include <cstdio>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <iterator>
#include <mutex>

namespace sailfish::file_log
{
namespace
{
// A full file becomes the ".1" one, replacing the older lines there.
long constexpr kMaxSize = 5 * 1024 * 1024;

std::mutex g_mutex;
std::FILE * g_file = nullptr;
std::string g_path;
// The handlers stay installed while enabled, also when a rotated file can't be reopened.
bool g_enabled = false;
// Set before the handler is installed, which other threads may call right away.
std::atomic<QtMessageHandler> g_qtHandler = nullptr;

std::FILE * OpenPrivateLog(std::string const & path, bool append)
{
  int const fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK |
                       (append ? O_APPEND : 0), S_IRUSR | S_IWUSR);
  if (fd < 0) return nullptr;
  struct stat st{};
  if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_uid != ::geteuid() || st.st_nlink != 1 ||
      ::fchmod(fd, S_IRUSR | S_IWUSR) != 0 || (!append && ::ftruncate(fd, 0) != 0)) {
    ::close(fd); return nullptr;
  }
  auto * result = ::fdopen(fd, append ? "a" : "w");
  if (!result) ::close(fd);
  return result;
}

void Write(char const * level, std::string const & where, std::string const &)
{
  std::lock_guard lock(g_mutex);
  if (!g_file) return;
  auto const time = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzz")).toStdString();
  // Retain source/level only: upstream messages may contain URLs, credentials or coordinates.
  auto const source = QFileInfo(QString::fromStdString(where)).fileName().toStdString();
  std::fprintf(g_file, "%s %s %s\n", time.c_str(), level, source.c_str());
  std::fflush(g_file);
  long const size = std::ftell(g_file);
  if (size < 0 || size < kMaxSize) return;
  std::fclose(g_file); g_file = nullptr;
  std::remove((g_path + ".1").c_str());
  std::rename(g_path.c_str(), (g_path + ".1").c_str());
  g_file = OpenPrivateLog(g_path, false);
}

void LogCore(base::LogLevel level, base::SrcPoint const & srcPoint, std::string const & message)
{
  Write(base::ToString(level).c_str(), DebugPrint(srcPoint), {});
  base::LogMessageDefault(level, srcPoint, "Diagnostic event");
}

void LogQt(QtMsgType type, QMessageLogContext const & context, QString const & message)
{
  char const * const levels[] = {"QDEBUG", "QWARNING", "QCRITICAL", "QFATAL", "QINFO"};
  auto const where = context.file ? std::string(context.file) + ':' + std::to_string(context.line) : std::string();
  Write(type >= 0 && type < static_cast<int>(std::size(levels)) ? levels[type] : "QT", where, {});
  if (auto const handler = g_qtHandler.load())
    handler(type, context, QStringLiteral("Diagnostic event"));
  else if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg)
    std::fprintf(stderr, "AtlasFish Qt diagnostic event (%d)\n", static_cast<int>(type));
}
}  // namespace

// Not in the maps folder, which can move to a memory card with the open file.
QString Path()
{
  return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/logs/atlasfish-diagnostics.log");
}

void Enable(bool enabled)
{
  // Initialised once on the GUI thread, including when file diagnostics are disabled.
  static bool handlersInstalled = false;
  if (!handlersInstalled) {
    base::SetLogMessageFn(&LogCore);
    g_qtHandler = qInstallMessageHandler(&LogQt);
    handlersInstalled = true;
  }
  if (enabled == IsEnabled())
    return;
  if (enabled)
  {
    auto const path = Path();
    QDir().mkpath(QFileInfo(path).path());
    {
      std::lock_guard lock(g_mutex);
      g_path = path.toStdString();
      g_file = OpenPrivateLog(g_path, true);
      if (!g_file)
      {
        // Handler takes the same mutex; avoid recursion on an open failure.
        return;
      }
      g_enabled = true;
    }
    LOG(LINFO, ("Private diagnostics enabled"));
  }
  else
  {
    std::lock_guard lock(g_mutex);
    if (g_file) std::fclose(g_file);
    g_file = nullptr;
    g_enabled = false;
  }
}

bool IsEnabled()
{
  std::lock_guard lock(g_mutex);
  return g_enabled;
}
}  // namespace sailfish::file_log
