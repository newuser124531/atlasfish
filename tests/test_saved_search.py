"""Compile the production saved-label/model methods with real Qt 5 and an engine fixture."""
import argparse
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

KIT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--qt-include',type=Path)
parser.add_argument('--qt-core',type=Path)
parser.add_argument('--qt-gui',type=Path)
args=parser.parse_args()
if args.qt_include and args.qt_core and args.qt_gui:
    flags=['-I'+str(args.qt_include),'-I'+str(args.qt_include/'QtCore'),'-I'+str(args.qt_include/'QtGui'),str(args.qt_core),str(args.qt_gui)]
elif args.qt_include or args.qt_core or args.qt_gui:
    parser.error('Specify --qt-include, --qt-core and --qt-gui together')
else:
    flags=shlex.split(subprocess.check_output(['pkg-config','--cflags','--libs','Qt5Core','Qt5Gui'],text=True))
# Qt 5 SDK headers can trigger warnings on newer compilers. Keep -Werror for
# the fixture and production methods, while treating external headers as system
# includes. Accept both pkg-config's joined -Ipath and separate -I path forms.
qt_flags=[]
iterator=iter(flags)
for flag in iterator:
    if flag == '-I':
        qt_flags.extend(['-isystem',next(iterator)])
    elif flag.startswith('-I'):
        qt_flags.extend(['-isystem',flag[2:]])
    else:
        qt_flags.append(flag)
flags=qt_flags
source=(KIT/'source/sailfish/search_model.cpp').read_text()
header=(KIT/'source/sailfish/search_model.hpp').read_text()
helpers=source[source.index('QString NormaliseSavedLabel('):source.index('}  // namespace\n')]
methods=[]
for signature in ['SearchModel::SearchModel(', 'int SearchModel::rowCount(', 'QVariant SearchModel::data(',
                  'void SearchModel::setQuery(',
                  'QHash<int, QByteArray> SearchModel::roleNames(', 'bool SearchModel::activate(',
                  'QVariantMap SearchModel::pointAt(', 'void SearchModel::showOnMap(',
                  'search::Results const & SearchModel::VisibleResults(',
                  'void SearchModel::setIncludeSavedPlaces(', 'void SearchModel::RebuildSavedResults(',
                  'search::Results SearchModel::MapResults(', 'void SearchModel::OnResults(']:
    start=source.index(signature);end=source.index('\n}\n',start)+3
    # The fixture uses an existing Qt signal with the same delivery semantics.
    methods.append(source[start:end].replace('&BookmarksNotifier::changed', '&BookmarksNotifier::objectNameChanged'))
enums='\n'.join(re.findall(r'  enum (?:Roles|OpenState)\n  \{.*?\n  \};',header,re.S))
fixture=(KIT/'tests/search_saved_fixture.cpp').read_text().replace('@PRODUCTION_ENUMS@',enums)
fixture=fixture.replace('@PRODUCTION_HELPERS@',helpers).replace('@PRODUCTION_METHODS@','\n'.join(methods))
with tempfile.TemporaryDirectory(prefix='atlasfish-saved-search-') as temporary:
    root=Path(temporary);cpp=root/'test.cpp';cpp.write_text(fixture);binary=root/'test'
    subprocess.run(['c++','-std=c++17','-fPIC','-Wall','-Wextra','-Werror',str(cpp),'-o',str(binary),*flags],check=True)
    subprocess.run([str(binary)],check=True)
