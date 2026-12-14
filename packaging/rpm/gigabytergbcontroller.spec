Name:           gigabytergbcontroller
Version:        0.1.1
Release:        1%{?dist}
Summary:        Qt Quick RGB lighting controller for Gigabyte motherboards
License:        GPL-3.0-or-later
URL:            https://github.com/Nick-Rashevsky/GigabyteRGBController
Source0:        GigabyteRGBController-%{version}.tar.gz
BuildRequires:  gcc-c++, cmake
%if 0%{?suse_version}
BuildRequires:  ninja, qt6-declarative-imports
%else
BuildRequires:  ninja-build
%endif
BuildRequires:  cmake(Qt6Core) >= 6.5.3
BuildRequires:  cmake(Qt6Quick), cmake(Qt6QuickControls2), cmake(Qt6QuickLayouts)
BuildRequires:  cmake(Qt6DBus), cmake(Qt6Test), cmake(Qt6LinguistTools)
Requires:       hicolor-icon-theme
%if 0%{?suse_version}
Requires:       qt6-declarative-imports
Recommends:     qt6-wayland
%else
Requires:       qt6-qtdeclarative%{?_isa}
Recommends:     qt6-qtwayland%{?_isa}
%endif

%description
Adjust RGB Fusion 2.0 lighting through a localized Qt Quick interface or from
the command line. Includes profiles, presets, themes, and restore units.

%prep
%autosetup -n GigabyteRGBController-%{version}

%build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=%{_prefix} -DBUILD_TESTING=ON
cmake --build build --parallel ${CMAKE_BUILD_PARALLEL_LEVEL:-%{_smp_build_ncpus}}

%check
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure

%install
DESTDIR=%{buildroot} cmake --install build

%files
%license LICENSE
%doc README.md
%{_bindir}/GigabyteRGBController
%{_datadir}/applications/GigabyteRGBController.desktop
%{_datadir}/icons/hicolor/scalable/apps/GigabyteRGBController.svg
%{_prefix}/lib/udev/rules.d/70-rgbfusion2.rules
%{_prefix}/lib/systemd/user/GigabyteRGBController-restore.service
%{_prefix}/lib/systemd/system/GigabyteRGBController-resume@.service
