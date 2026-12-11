# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only

Name:       harbour-enginetest

Summary:    Test of the Euro-Office engine on Sailfish OS
Version:    0.0.1
Release:    1
License:    AGPL-3.0-only
URL:        https://github.com/fsilye
Source0:    %{name}-%{version}.tar.bz2
ExclusiveArch: aarch64
Requires:   sailfishsilica-qt5
BuildRequires:  pkgconfig(sailfishapp)
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Gui)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  cmake

# The engine's libraries come ready and stripped, and are the app's own
%define debug_package %{nil}
%define __strip /bin/true
%define __provides_exclude_from ^%{_datadir}/.*$
%define __requires_exclude_from ^%{_datadir}/.*$

%description
Opens, draws and edits sample documents with the Euro-Office engine on the
phone and measures the time and memory it takes. For developers.

%prep
%setup -q -n %{name}-%{version}

%build
%cmake
%make_build

%install
%make_install

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
