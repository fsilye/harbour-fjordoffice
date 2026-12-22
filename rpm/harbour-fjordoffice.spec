# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only

Name:       harbour-fjordoffice

Summary:    Office documents on Sailfish OS
Version:    0.28
Release:    1
License:    AGPL-3.0-only
URL:        https://github.com/fsilye/harbour-fjordoffice
Source0:    %{name}-%{version}.tar.bz2
ExclusiveArch: aarch64
Requires:   sailfishsilica-qt5
Requires:   qt5-qtdeclarative-import-folderlistmodel
Requires:   qt5-qtdeclarative-import-multimedia
BuildRequires:  pkgconfig(sailfishapp)
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Gui)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  qt5-qttools-linguist
BuildRequires:  desktop-file-utils
BuildRequires:  cmake

# The engine's libraries come ready and stripped, and are the app's own
%define debug_package %{nil}
%define __strip /bin/true
%define __provides_exclude_from ^%{_datadir}/.*$
%define __requires_exclude_from ^%{_datadir}/.*$

%description
FjordOffice is being made to view and edit text documents, spreadsheets,
presentations and PDFs on 64-bit Sailfish OS phones. This early version
shows them, and XPS and DjVu files, and can edit and save text documents.

It is a modified version of, and based on, ONLYOFFICE, originally developed
by Ascensio System SIA, and Euro-Office. It is not made or supported by
either.

%prep
%setup -q -n %{name}-%{version}

%build
%cmake -DAPP_VERSION=%{version}
%make_build

%install
%make_install

desktop-file-install --delete-original \
    --dir %{buildroot}%{_datadir}/applications \
    %{buildroot}%{_datadir}/applications/*.desktop

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
