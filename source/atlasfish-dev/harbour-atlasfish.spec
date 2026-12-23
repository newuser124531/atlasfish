Name: harbour-atlasfish
Version: 1.0.1
Release: 1
Summary: AtlasFish - independent native Sailfish navigation
License: %{atlasfish_harbour_license}
Vendor: AtlasFish
Packager: AtlasFish contributors
URL: https://github.com/newuser124531/atlasfish
Requires: sailfishsilica-qt5
Requires: libkeepalive
%global debug_package %{nil}
%global _build_id_links none
%global __provides_exclude_from ^%{_datadir}/%{name}/lib/.*$
%global __requires_exclude %{atlasfish_private_requires}

%description
Independent offline maps and navigation for Sailfish OS, based on CoMaps.

%prep
%build
%install
mkdir -p %{buildroot}
cp -a "%{atlasfish_stage}/." %{buildroot}/

%files
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
