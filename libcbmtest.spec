Name:           libcbmtest
Version:        1.0.0
Release:        1%{?dist}
Summary:        A Commodore 64 debugging/unit-testing simulator

License:        MIT
URL:            https://github.com/pawelkrol/libcbmtest
Source0:        https://github.com/pawelkrol/%{name}/archive/refs/tags/%{name}-%{version}.tar.gz

BuildRequires:  boost-devel
BuildRequires:  doctest-devel
BuildRequires:  gcc-c++
BuildRequires:  make

%description
A Commodore 64 debugging/unit-testing simulator with a gdb-like
style of commands based on the modified version of the "sim65"
program originally developed by Ullrich von Bassewitz.

%package        devel
Summary:        Development files for %{name}
Requires:       %{name}%{?_isa} = %{version}-%{release}
Requires:       boost-devel

%description    devel
The %{name}-devel package contains libraries and header files for
developing applications that use %{name}.

%global debug_package %{nil}
%prep
%autosetup

%build
%make_build

%install
%make_install
ln -sf %{name}.so.%{version} %{buildroot}%{_libdir}/%{name}.so.1
ln -sf %{name}.so.1 %{buildroot}%{_libdir}/%{name}.so

%check
%make_build check

%files
%doc README.md
%license LICENSE.md
%{_libdir}/%{name}.so.1
%{_libdir}/%{name}.so.%{version}
%{_datadir}/cbmtest/

%files devel
%{_includedir}/cbmtest/
%{_libdir}/%{name}.so

%changelog
* Sat Dec 26 2026 Pawel Krol <djgruby@gmail.com> - 1.0.0-1
- Initial release with a built-in 6510 processor simulator and
a suite of gdb-like program execution commands.
