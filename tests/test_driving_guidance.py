"""Exercise the production driving voice, recovery and route progress decisions."""
from pathlib import Path
import subprocess
import tempfile

KIT = Path(__file__).resolve().parents[1]
methods = []
for filename, signatures in (
    ('position_monitor.cpp', ('bool PositionMonitor::Refines(', 'bool PositionMonitor::KeepCurrent(')),
    ('routing.cpp', ('Routing::VoiceSelection Routing::SelectVoice(', 'void Routing::SaveRouteForRestart()',
                     'bool Routing::ResumeDrivingAtPosition()', 'void Routing::UpdateDrivingProgress()')),
    ('map_item.cpp', ('void MapItem::switchMyPositionMode()', 'void MapItem::OnMyPositionModeChanged(',
                       'bool MapItem::GuidancePositionReady() const', 'void MapItem::UpdateLocationService()',
                      'QVariantMap MapItem::planningPosition() const', 'QVariantMap MapItem::routePlanningPosition() const',
                      'void MapItem::OnApplicationStateChanged(',
                      'void MapItem::ReconnectLocation()',
                      'void MapItem::InvalidateLocation()', 'void MapItem::OnLocationError(',
                      'void MapItem::SetLocationUnavailable(',
                      'void MapItem::OnLocationUpdated(', 'void MapItem::OnMeasuredPosition(', 'void MapItem::ShowApproximateLocation(',
                      'location::GpsInfo const * MapItem::ApproximateLocation()',
                      'void MapItem::RefreshApproximateLocation()',
                      'void MapItem::ClearApproximateLocation()', 'void MapItem::CenterOnApproximateLocation()')),
):
    source = (KIT/'source/sailfish'/filename).read_text()
    for signature in signatures:
        start = source.index(signature)
        methods.append(source[start:source.index('\n}\n', start) + 3])
fixture = (KIT/'tests/driving_guidance_fixture.cpp').read_text()
with tempfile.TemporaryDirectory(prefix='atlasfish-driving-guidance-') as directory:
    cpp = Path(directory)/'test.cpp'
    binary = cpp.with_suffix('')
    cpp.write_text(fixture.replace('@PRODUCTION_METHODS@', '\n'.join(methods)))
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-ffast-math', '-fno-finite-math-only',
                    '-I'+str(KIT/'source'),
                    str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('Driving voice fallback, map visibility, route recovery, location quality and reconnect checks passed.')
