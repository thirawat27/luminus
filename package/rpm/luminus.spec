# The files are ready: package/make.sh says where they lie.
%global debug_package %{nil}
%global __provides_exclude ^(%{private})\\.so
%global __requires_exclude ^(%{private})\\.so
%global __brp_check_rpaths %{nil}
%global _build_id_links none

Name: luminus
Version: %{number}
Release: 1.%{place}
Summary: A Wayland window manager that is easy to set up
License: Apache-2.0 AND MIT
URL: https://github.com/thirawat27/luminus
# Without it nobody but root may go to another console.
Requires: polkit
Requires: systemd-pam
Requires: xkeyboard-config
# What the first start needs. A choice such as (foot or kitty) would not take the first one here.
Recommends: adwaita-cursor-theme
Recommends: foot
Recommends: fuzzel
Recommends: grim
Recommends: mesa-dri-drivers
Recommends: slurp
Recommends: swaylock
Recommends: wireplumber
Recommends: wl-clipboard
Recommends: xdg-desktop-portal
Recommends: xdg-desktop-portal-gtk
Recommends: xdg-desktop-portal-wlr
Recommends: xorg-x11-server-Xwayland

%description
One line in a file for each thing, changes that count at once, tabs, windows
that arrange themselves, blur and round corners.

%install
cp -a %{ready}/. %{buildroot}/

%files -f %{list}
