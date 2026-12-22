"""Verify that the search highlight projects the currently selected place only."""

from pathlib import Path
import subprocess
import tempfile

KIT = Path(__file__).resolve().parents[1]
source = (KIT / 'source/sailfish/map_item.cpp').read_text()
methods = []
for signature in ('void MapItem::markSearchSelection()', 'bool MapItem::isSearchSelection()',
                  'void MapItem::clearSearchSelection()', 'void MapItem::UpdateSearchSelectionPixel()',
                  'QPointF MapItem::ProjectMapPoint(', 'void MapItem::OnMapFramePresented()'):
    start = source.index(signature)
    methods.append(source[start:source.index('\n}\n', start) + 3])
fixture = (KIT / 'tests/search_map_selection_fixture.cpp').read_text()
with tempfile.TemporaryDirectory(prefix='atlasfish-search-map-selection-') as directory:
    cpp = Path(directory) / 'test.cpp'
    binary = cpp.with_suffix('')
    cpp.write_text(fixture.replace('@PRODUCTION_METHODS@', '\n'.join(methods)))
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('The map search mark follows the selected coordinates and clears on replacement or close.')
