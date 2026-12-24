"""Upgrade a copy of a verified AtlasFish managed source tree for the test build."""
import hashlib
import json
from pathlib import Path
import shutil
import sys


# The first Harbour test ZIP predates the package metadata correction.
HARBOUR_SOURCE_MANIFESTS = {
    'ab9674a3fad3193f1a99bd19940e73ccf0e7440c513cb1e089e24d0eea1bd2ce',
    '4cd872ef4109b8a716299f64230d873fd3fd9ee2a9278640e12cc4d083c4dfb7',
    '3c4f85215db647479a803f1a8b9f6c3521c8e04049a568b2fcc239b275ea3a3b',
    'ea8c7e77dc02bbdea6d80f3a72334f228f7d89a03c3f46c36a9512ddeb479c52',
    'ecb510cc0c01779338aef24d4af85381db10724d056e1378659afad65d07a161',
}

MANIFESTS = (
    ('1.0.7', '3b0239a9a1f21e4f4801dc1f0bc7bda471a7992e6e6ddbef628c98f8351cf548'),
    ('0.6.0-13', 'd93380c5efd3a633d2206b61faf5407c0ed06e9dd8ebd023544c5f1889ad450a'),
    ('0.6.0-12', 'e4c82ead8ef1fafb1255de6c05c50a53e9a8a81c57028571b679193118405db9'),
    ('0.6.0-11', '9eeebde0b605e4975a3766b68a813d4272efef2f66f90081dde1860c120d829b'),
    ('0.6.0-10', '3e7584996e29918cd862cb918eff6a5064a3f4e569f3f655004a952fb363ae1f'),
    ('0.6.0-9', 'c69bf7ae06a22418ad7a72d4a46eea9d3b3ea8285e5057dc3c3eb5e10a167b2a'),
    ('0.6.0-9', 'e47d6d12d0f6cb1a064f23d598e145eb05fff511d0a0a6fe04ee846b4772d367'),
    ('0.6.0-8', '1bf89b10638d594a7f20e320289e438d8940dfdba6209c58c3c56e485e1f961a'),
    ('0.6.0-7', 'c668af73a9c77bb984beacf3c2f8e91fd5c16c96a24351deec42ffb9c054a7f7'),
    ('0.6.0-6', 'd5e9e18750528146f8c336cd3b1c6e673f853a86575103ee9e4e856db86f1bed'),
    ('0.6.0-5', '0a3d75abe28deef34b79c10e533df8bd4e1319a67770861f735bfded8d2c2ce6'),
    ('0.6.0-4', '5fc9298b1c6a1875bc838810c4803c39c41f3f7d522874699a114c60e0047e9f'),
    ('0.6.0-3', '090c0f590f619c93556072a000b3a5f0bbfe0cc5e7e2e00127c28c2b0452a376'),
    ('0.6.0-2', '5569375c6df0edb5fdaece63bdf006f9dbc4bc6a774a5ed350423c996c211388'),
    ('0.6.0-1', 'b743730954e270393f702ba508d6fe48f4f0e1c0f17f53daef80bf8bcb8ea6cf'),
    ('0.5.4-30', '9037eb9755bab1ab45fd26c50a6f10e83b2b4df23ce84b14078e9c7ac54afcf5'),
    ('0.5.4-29', 'd079512a58c680a20d896dfbb85f7a24e63b238df3455f2c7e9752fefd4afafd'),
    ('0.5.4-28', 'fe19f3da21b76efcaa9972902930c655803efaa02f819f326b00a87c5fad420f'),
    ('0.5.4-27', 'b24f6276ed69dad742435132461f08520f980f071b7569b0e66e3474e6c38462'),
    ('0.5.4-26', '99543a531226189ad043b787cd1ba6a2c5152ea4c7d264ed208ce4b3b42a07ae'),
    ('0.5.4-25', '96cec79b9d5e0a9e5fea71ab99c68d24462da76ca95744894f65a4ac57d62448'),
    ('0.5.4-24', 'dfb9b37ed6adff38597b9a7cc4381907e8982ead520a03db46405d2c641a6d81'),
    ('0.5.4-23', 'f62dc1281ca28262b7b5b9f6a5a9b6d727c1b3764797134f06f1ea72bc7f9798'),
    ('0.5.4-23', 'd8617689fd68e667aa3e5bc3c4728f9b65d4fd071edac8a0c8f093fcc73b4fad'),
    ('0.5.4-22', '196f1e8ac73cbefdc5e506ad2bb8d66b462a75de46016274f40660bf10777b0b'),
    ('0.5.4-21', 'f97a2166827efb56128c55fe0acb291daed6e5281d0be20fd1bc0c26f379b9be'),
    ('0.5.4-20', 'fa0f1b38fedd3f24613ff01ed09301095ac6605b11a23fc623e86cf6d6443404'),
)

PINNED_UPSTREAM = {
    'sailfish/qml/pages/VisibilityButton.qml': '6524975dc890711a97c75f7e5c4ccb8bb5c7e167cca4867306f26bca7b831615',
    'sailfish/qml/pages/icons.js': '6421068a8f41135b6baf5250cb9fdd11aeb00e6a6e0d9b8f7a1ccb759637d50c',
    'libs/indexer/reviews_loader.cpp': '83f965e5f92d5c98d00d1eb22cbf9ebcf441cbe9d40e23cbd28da64c3595c2a1',
    'libs/indexer/reviews_loader.hpp': 'c4a964c5da5452bca3a98d74a4f0fbf4272ef1682c84113bb49c83662017344c',
    'libs/indexer/reviews_serdes.hpp': 'f3cdeb37fdd34a1eb92e59acfcb128ec2ba6f6613ae3f12446554c4a1bb45984',
    'libs/map/everywhere_search_params.hpp': 'a86c75be8f5d64c0875c6bc698b0ea7333b8f75a5583bffb3df9e9aa7f8e78bb',
    'libs/map/search_api.cpp': '764533d5a7102a4ed2fecf6399644950851d87dc17f4702f842c4422ab6b270c',
    'libs/search/intermediate_result.cpp': 'e10dd048c46d5d4bddc2b9c113c37840cffbfc53df3b7c1592c8ecfcabf78677',
    'libs/search/processor.cpp': '5fbf5d1036ae3cdbd7226e238de683bab405e4df892b7ed7dcc975f20b19cb9e',
    'libs/search/ranker.cpp': '34d67f34cb55ad5e7be4112efff7942498352f9a3cc18535b9118b30a11201b0',
    'libs/search/ranker.hpp': 'd84b485726d6e506520cd5a040154457120f27d5ea65e381cda4d6875ae95118',
    'libs/search/result.hpp': 'a4347c680008532f46694e5d092edc001f0dc3b11154376cec3dbf449eddb47e',
    'libs/search/search_params.hpp': '27a7c796df6b9a9e312be97533f710a8c9fc2e8d109accf03c5c59ada4f22fb9',
    'sailfish/place_page.cpp': 'a2ade2961df54849694b04d1cf9b58eeb96f0c9a23c00dd6e34508ca8c29d0ae',
    'sailfish/place_page.hpp': 'ff894f30a3ef683c8463092fa673bf34ce1013ad30226acbe3602225db1e9519',
    'libs/map/routing_manager.cpp': 'af32e182f510c810634cc9f88781e8e6504f7c43c32dbaa65750e7f6588b02d4',
    'libs/map/routing_manager.hpp': 'dfc6e48bf4667006cb0050f09f338bf5ba60cff22a33d720ce3e574751d7bdc3',
}


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def find_workspace(developer):
    candidates = []
    for version, digest in MANIFESTS:
        for path in developer.glob(f'atlasfish-{version}.*/build'):
            manifest = path / 'kit/source-manifest.json'
            if ((path / 'source/.git').is_dir() and (path / 'bootstrap-inputs.json').is_file()
                    and (path / 'build-tools/bin/jq').is_file() and (path / 'atlasfish-0.5.4.rpm').is_file()
                    and manifest.is_file() and sha256(manifest.read_bytes()) == digest):
                candidates.append((version, path))
    if candidates:
        _, path = max(candidates, key=lambda item: (
            tuple(map(int, item[0].replace('-', '.').split('.'))),
            (item[1] / 'build/build.ninja').is_file(),
            (item[1] / 'build/.ninja_log').stat().st_mtime_ns
            if (item[1] / 'build/.ninja_log').is_file() else 0,
            (item[1] / 'bootstrap-inputs.json').stat().st_mtime_ns,
        ))
        print(path)


def upgrade_source(previous_manifest, kit, source):
    sys.path.insert(0, str(kit))
    from source_utils import checked
    from verify_source import verify

    previous = previous_manifest.read_bytes()
    verified_manifests = {digest for _, digest in MANIFESTS} | HARBOUR_SOURCE_MANIFESTS
    if sha256(previous) not in verified_manifests:
        raise SystemExit('The previous build does not match a supported source manifest.')
    old = json.loads(previous)
    new = json.loads((kit / 'source-manifest.json').read_text())
    retired = old['sha256'].keys() - new['sha256'].keys()
    allowed = {'sailfish/qml/pages/'+name+'.qml' for name in (
        'OfflinePacksPage', 'PositioningPage', 'ReviewLoginPage', 'ReviewMode', 'SailNavAccountSetupPage',
        'RouteTopBar')}
    if old['upstream_commit'] != new['upstream_commit'] or not retired <= allowed:
        raise SystemExit('The previous build uses a different managed source layout.')
    for name, digest in old['sha256'].items():
        if sha256(checked(source, name).read_bytes()) != digest:
            raise SystemExit('Previous prepared source differs at ' + name)
    # Only remove checksum-verified obsolete pages from this new build copy.
    for name in retired:
        checked(source, name).unlink()
    for name, digest in new['sha256'].items():
        if digest == old['sha256'].get(name):
            continue
        target = checked(source, name)
        if name not in old['sha256'] and target.exists():
            if sha256(target.read_bytes()) != PINNED_UPSTREAM.get(name):
                raise SystemExit('Previous upstream source differs at ' + name)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(checked(kit / 'source', name), target)
    print(f'Verified {verify(source, kit)} updated managed source files.')


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--find':
        find_workspace(Path(sys.argv[2]))
    else:
        upgrade_source(*map(Path, sys.argv[1:]))
