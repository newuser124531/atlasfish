Name: comapsfish
Version: 0.3.2
Release: 1
Summary: Independent native Sailfish navigation using CoMaps
License: Apache-2.0
URL: https://comaps.app
Requires: sailfishsilica-qt5
Requires: libkeepalive
%global debug_package %{nil}
%global _build_id_links none
%global __provides_exclude_from ^%{_datadir}/%{name}/lib/.*$
%global __requires_exclude ^libcomapsfish.*$
%description
Independent navigation application based on the CoMaps C++ engine and unofficial native Sailfish port, with SailNav-derived journey planning.
%prep
%build
%install
mkdir -p %{buildroot}
cp -a "%{comapsfish_stage}/." %{buildroot}/
%files
%{_bindir}/comapsfish
%{_bindir}/comapsfish-neural-tts
%{_bindir}/comapsfish-voice-player
%{_bindir}/comapsfish-voice-install
%{_datadir}/comapsfish
%{_datadir}/applications/comapsfish.desktop
%{_datadir}/icons/hicolor/*/apps/comapsfish.png
%{_sysconfdir}/sailjail/permissions/comapsfish.profile
