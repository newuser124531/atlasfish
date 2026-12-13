#!/usr/bin/env python3
"""Compile the real changed Routing method bodies against a small engine fixture."""
import pathlib
import re
import subprocess
import tempfile

KIT = pathlib.Path(__file__).resolve().parents[1]
source = (KIT / 'source/sailfish/routing.cpp').read_text()
header = (KIT / 'source/sailfish/routing.hpp').read_text()
signatures = [
    'void Routing::routeFromPlace()',
    'void Routing::routeToPlace()',
    'bool Routing::TakePlacePoint(RouteMarkData & point)',
    'bool Routing::EnsureDefaultStart()',
    'void Routing::OnPositionFound()',
    'void Routing::OnPointsChanged()',
    'void Routing::AddPoint(RouteMarkData && point)',
    'void Routing::setRouterType(int type)',
    'void Routing::setStartToMyPosition()',
    'void Routing::removePoint(int index)',
    'void Routing::removePlacePoint()',
    'void Routing::movePoint(int from, int to)',
    'void Routing::reverseRoute()',
    'bool Routing::canReverse() const',
    'void Routing::CloseRoute()',
    'void Routing::restoreSavedRoute()',
    'bool Routing::routeToSavedPlace(int type, QVariantMap const & point)',
    'void Routing::planRoute(int routerType, QVariantList const & points)',
]
methods = []
for signature in signatures:
    start = source.index(signature + '\n{')
    end = source.index('\n}\n', start) + 3
    methods.append(source[start:end])
member = re.search(r'^  bool m_useDefaultStart = true;$', header, re.M)
assert member, 'Expected routing default member is missing'
fixture = (KIT / 'tests/route_origin_fixture.cpp').read_text()
fixture = fixture.replace('@DEFAULT_START_MEMBER@', member.group(0))
fixture = fixture.replace('@REAL_ROUTING_METHODS@', '\n\n'.join(methods))
with tempfile.TemporaryDirectory(prefix='atlasfish-route-origin-') as tmp:
    root = pathlib.Path(tmp)
    cpp = root / 'route-origin.cpp'
    executable = root / 'route-origin'
    cpp.write_text(fixture)
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-Wno-sign-compare',
                    str(cpp), '-o', str(executable)], check=True, timeout=60)
    subprocess.run([str(executable)], check=True, timeout=10)
