Name:           framecut
Version:        %{framecut_version}
Release:        1.kwin%{kwin_version}%{?dist}
Summary:        Screenshot and screen recording controls for KDE Plasma Wayland
License:        GPL-2.0-or-later AND LGPL-2.1-or-later
URL:            https://github.com/Svovoniks/Framecut
ExclusiveArch:  x86_64
Requires:       %{kwin_package}
Requires:       bash, python3, wl-clipboard, diffutils
Requires:       /usr/bin/kbuildsycoca6, /usr/bin/kwriteconfig6, /usr/bin/kreadconfig6
Requires:       /usr/bin/qdbus-qt6, /usr/bin/ffmpeg
Recommends:     pipewire-pulseaudio

# The archive has already been stripped by tools/package. The plugin is private.
%global debug_package %{nil}
%global source_date_epoch_from_changelog 0
%global __provides_exclude_from ^/usr/lib/framecut/.*$

%description
Capture a display, window or area from the desktop or Overview.
Run framecut install as your desktop user to enable the effect.

%install
mkdir -p "%{buildroot}"
cp -a "%{payload}/." "%{buildroot}/"

%files
/usr/bin/framecut
/usr/lib/framecut
