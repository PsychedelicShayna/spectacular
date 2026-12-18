# Maintainer: Alexandra Shayna Kömmerling
#
# Packages the working tree as it stands, not a released tarball: this fork is developed
# and installed locally, so the version is derived from the committed git state.

pkgname=spectacular-local
pkgver=6.7.80.r3326.g1eae1c22386f
pkgrel=1
pkgdesc='Spectacular screenshot and annotation utility (local committed fork)'
arch=('x86_64')
url='https://github.com/PsychedelicShayna/spectacular'
license=('GPL-2.0-or-later')
# qt6-imageformats: WebP and TIFF images, which Open and Insert Image offer.
depends=('kollage-local' 'kconfig' 'kcoreaddons' 'kcrash' 'kdbusaddons' 'kglobalaccel'
         'kguiaddons' 'ki18n' 'kio' 'kirigami' 'knotifications' 'kpipewire' 'prison'
         'kstatusnotifieritem' 'kwidgetsaddons' 'kwindowsystem' 'kxmlgui' 'layer-shell-qt'
         'libx11' 'libxcb' 'purpose' 'qt6-base' 'qt6-declarative' 'qt6-imageformats'
         'qt6-multimedia' 'qt6-wayland' 'tesseract')
# dbus: configuring the tests looks up dbus-run-session, which runs the startup test
# on its own session bus.
makedepends=('cmake' 'ninja' 'extra-cmake-modules' 'git' 'plasma-wayland-protocols' 'dbus')
# appstream: check() validates the shipped metadata with appstreamcli.
checkdepends=('appstream')
# Deliberately coinstallable with the system spectacle: this fork uses its own binary
# name, application id and config file, so neither package clobbers the other.
options=('!strip')
source=()
_source_root=${SPECTACULAR_SOURCE_DIR:-$startdir}

pkgver() {
    cd "$_source_root"
    # The declared project version is authoritative; a bare tag can lag behind it and would
    # make a newer build look like a downgrade to pacman.
    local base
    base=$(sed -n 's/^set(PROJECT_VERSION "\([^"]*\)").*/\1/p' CMakeLists.txt | head -n1)
    printf '%s.r%s.g%s' "${base:-6.7.80}" "$(git rev-list --count HEAD)" "$(git rev-parse --short=12 HEAD)"
}

build() {
    cmake -S "$_source_root" -B "$srcdir/build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr \
        -DBUILD_TESTING=ON
    cmake --build "$srcdir/build"
}

check() {
    # ECM's appstreamtest validates whatever is already installed on the system, which says
    # nothing about this build and cannot pass until it is installed. Validate the metadata
    # this package actually ships, then run the real test suite.
    appstreamcli validate --no-net "$_source_root/desktop/io.github.psychedelicshayna.spectacular.appdata.xml"
    ctest --test-dir "$srcdir/build" --output-on-failure -E appstreamtest
}

package() {
    DESTDIR="$pkgdir" cmake --install "$srcdir/build"
}
