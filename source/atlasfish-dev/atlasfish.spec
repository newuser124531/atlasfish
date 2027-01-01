Name: atlasfish
Version: 1.0.10
Release: 1
Summary: Newuser Atlas - independent native Sailfish navigation
License: Apache-2.0 AND CC-BY-3.0
Vendor: AtlasFish
Packager: AtlasFish contributors
URL: https://github.com/newuser124531/atlasfish
Requires: sailfishsilica-qt5
Requires: libkeepalive
%global debug_package %{nil}
%global _build_id_links none
%global __provides_exclude_from ^%{_datadir}/%{name}/lib/.*$
%global __requires_exclude ^libatlasfish.*$
%description
Independent navigation application based on the CoMaps C++ engine and unofficial native Sailfish port, with SailNav-derived journey planning.
%prep
%build
%install
mkdir -p %{buildroot}
cp -a "%{atlasfish_stage}/." %{buildroot}/
%files
%{_bindir}/atlasfish
%{_bindir}/atlasfish-neural-tts
%{_bindir}/atlasfish-voice-player
%{_bindir}/atlasfish-voice-install
%{_datadir}/atlasfish
%{_datadir}/applications/atlasfish.desktop
%{_datadir}/icons/hicolor/*/apps/atlasfish.png
%{_sysconfdir}/sailjail/permissions/atlasfish.profile
