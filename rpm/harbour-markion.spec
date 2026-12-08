Name:       harbour-markion
Summary:    Markdown reader for Sailfish OS
Version:    1.3.0
Release:    3
License:    MIT
URL:        https://github.com/speactra/harbour-markion
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5 >= 0.10.9
Requires:   qt5-plugin-imageformat-jpeg
Requires:   qt5-plugin-imageformat-gif
Requires:   qt5-qtsvg-plugin-imageformat-svg
BuildRequires: pkgconfig(sailfishapp) >= 1.0.2
BuildRequires: pkgconfig(Qt5Core)
BuildRequires: pkgconfig(Qt5Qml)
BuildRequires: pkgconfig(Qt5Quick)
BuildRequires: pkgconfig(Qt5DBus)
BuildRequires: pkgconfig(Qt5Concurrent)
BuildRequires: desktop-file-utils

%description
Markion is a native, offline Markdown reader for Sailfish OS: tables,
code blocks, task lists, local images, a table of contents, search,
links between local documents, colour schemes and remembered reading
positions. Markdown is parsed with the bundled MD4C.

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5
%make_build

%install
%qmake5_install
%{__strip} %{buildroot}%{_bindir}/%{name}
desktop-file-install --delete-original --dir %{buildroot}%{_datadir}/applications %{buildroot}%{_datadir}/applications/*.desktop

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png

%changelog
* Tue Dec 08 2026 Alexander Eriksson - 1.3.0-3
- Built against Sailfish OS 5.0, so it installs on 5.0 as well as 5.1.
- Also built for armv7hl.
- Reviewed wording and Sailfish OS terms for each language.
- License notices on the About page are shown in English.
* Mon Dec 07 2026 Alexander Eriksson - 1.3.0-2
- Project URL in the package.
* Mon Dec 07 2026 Alexander Eriksson - 1.3.0-1
- Translations into Danish, Estonian, Finnish, French, German,
  Icelandic, Italian, Latvian, Lithuanian, Norwegian Bokmal, Polish
  and Spanish; the AI disclosure is translated too.
- App icon on the Sailfish Notes base shape, filling the canvas.
- Opaque panel while selecting blocks.
* Mon Dec 07 2026 Alexander Eriksson - 1.2.0-1
- Select several blocks in the document and copy them together.
- Text selection page: copy buttons always in reach, settled
  selections are copied with a notice.
- File picker shows only home and memory cards.
* Mon Dec 07 2026 Alexander Eriksson - 1.1.0-1
- Colour schemes for the reading view (Paper, Sepia, Night, Black,
  Gruvbox, Solarized, Nord, Dracula) and an optional grain texture.
- Text selection works: the selection page focuses its text.
- App icon in the Sailfish tile shape; author and AI disclosure in About.
* Mon Dec 07 2026 Alexander Eriksson - 1.0.0-1
- First release: native Markdown reader.
