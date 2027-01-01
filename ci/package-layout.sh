# Shared install layout for the existing native build and the Harbour variant.
version=1.0.10
app=atlasfish
harbour=OFF
voice_rel=usr/bin
audit_args=()
if [[ ${ATLASFISH_HARBOUR:-0} == 1 ]]; then
  app=harbour-atlasfish
  harbour=ON
  voice_rel=usr/share/$app/libexec
  audit_args=(--harbour)
fi
app_rel=usr/share/$app
desktop_rel=usr/share/applications/$app.desktop
rpm_name=$app-$version-1.aarch64.rpm
