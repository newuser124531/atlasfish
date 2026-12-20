#pragma once

#include <QString>
#include <functional>

namespace sailfish
{
namespace offline_storage
{
enum class Kind { Maps, Voices, Transit };

QString DefaultPath(Kind kind);
QString ActivePath(Kind kind);
// Makes a dedicated AtlasFish folder inside the chosen parent.
QString Destination(Kind kind, QString const & parent);
bool EnsureDirectory(QString const & path);

bool HasPendingMove();
bool ScheduleMove(Kind kind, QString const & path);
// Called before maps, voices or transit files are opened.
bool ApplyPendingMoves(std::function<void(double)> const & progress);
}
}
