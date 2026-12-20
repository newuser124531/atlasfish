#pragma once

#include <QString>
#include <functional>

namespace sailfish
{
namespace offline_storage
{
enum class Kind { Maps, Voices, Transit };

QString InternalRoot();
// Empty if an older installation still uses separate folders.
QString SelectedRoot();
QString ActivePath(Kind kind);
// Resolve a dedicated AtlasFish folder inside the chosen parent.
QString Destination(QString const & parent);
bool IsAvailable(QString const & root);
bool EnsureDirectory(QString const & path);

bool HasPendingMove();
bool ScheduleMove(QString const & root);
// Called before maps, voices or transit files are opened.
bool ApplyPendingMove(std::function<void(double)> const & progress);
}
}
