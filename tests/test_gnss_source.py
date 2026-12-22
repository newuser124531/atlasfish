"""Run the actual native source on a private session bus with a simulated provider."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / "source"
qt_bin = subprocess.check_output(["pkg-config", "--variable=host_bins", "Qt5Core"], text=True).strip()
moc = os.environ.get("ATLASFISH_MOC", str(Path(qt_bin) / "moc") if qt_bin else "moc")
with tempfile.TemporaryDirectory(prefix="atlasfish-gnss-") as directory:
    work = Path(directory)
    (work / "platform").mkdir()
    (work / "platform/location.hpp").write_text("""#pragma once
namespace location {
enum Source { EUndefined, EGeoClue2 };
struct GpsInfo {
  Source m_source = EUndefined;
  double m_timestamp = 0, m_latitude = 0, m_longitude = 0, m_horizontalAccuracy = 0;
  double m_altitude = 0, m_verticalAccuracy = -1, m_speed = -1, m_bearing = -1;
};
}
""")
    (work / "base").mkdir()
    (work / "base/logging.hpp").write_text("#define LOG(level, message) do {} while (false)\n")
    output = work / "moc_gnss.cpp"
    subprocess.run([moc, str(src / "sailfish/gnss_location_source.hpp"), "-o", str(output)], check=True)
    flags = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "Qt5DBus"], text=True))
    binary = work / "gnss"
    subprocess.run(["c++", "-std=c++17", "-fPIC", "-Wall", "-Wextra",
                    "-I"+str(work), "-I"+str(src), str(src / "sailfish/gnss_location_source.cpp"),
                    str(output), str(root / "tests/gnss_source_fixture.cpp"), *flags, "-o", str(binary)], check=True)
    subprocess.run(["dbus-run-session", "--", str(binary)], check=True, timeout=20,
                   env=dict(os.environ, XDG_RUNTIME_DIR=str(work)))
print("Native GNSS D-Bus subscription, silent receiver recovery, signal decoding and teardown passed.")
