# Thin wrapper around CMake and makepkg so the local package can be built and installed
# with one command. CMake still owns the actual build; this only sequences it.
#
#   make            build into build/
#   make test       build, then run the test suite
#   make package    produce dist/*.pkg.tar.zst
#   sudo make install   package (as the invoking user) then pacman -U the result
#   sudo make install-all   same, but build and install Kollage first
#   make clean      remove build/ and dist/
#
# Spectacular links against the Kollage fork, so the two move together: after changing
# Kollage, use install-all rather than install.

BUILD_DIR    ?= build
DIST_DIR     ?= dist
KOLLAGE_DIR  ?= ../kollage
# makepkg refuses to run as root, so under sudo we hand that step back to the real user.
BUILD_USER := $(if $(SUDO_USER),$(SUDO_USER),$(shell id -un))
PACMAN     := $(if $(filter 0,$(shell id -u)),pacman,sudo pacman)

.PHONY: all build test package install install-all clean

all: build

build:
	cmake -S . -B $(BUILD_DIR) -G Ninja \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_INSTALL_PREFIX=/usr \
		-DBUILD_TESTING=ON
	cmake --build $(BUILD_DIR)

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

# makepkg's scratch dirs default to $startdir/{src,pkg} — and $startdir/src is this repo's
# actual source tree. BUILDDIR relocates them so packaging can never touch it.
PKG_BUILDDIR := $(CURDIR)/$(BUILD_DIR)/makepkg

package:
	mkdir -p $(DIST_DIR) $(PKG_BUILDDIR)
	@if [ "$$(id -u)" = 0 ]; then \
		echo "makepkg cannot run as root; building as $(BUILD_USER)"; \
		sudo -u $(BUILD_USER) env PKGDEST="$(CURDIR)/$(DIST_DIR)" BUILDDIR="$(PKG_BUILDDIR)" makepkg --force --noconfirm; \
	else \
		PKGDEST="$(CURDIR)/$(DIST_DIR)" BUILDDIR="$(PKG_BUILDDIR)" makepkg --force --noconfirm; \
	fi

install: package
	@pkg=$$(ls -t $(DIST_DIR)/*.pkg.tar.zst 2>/dev/null | head -n1); \
	if [ -z "$$pkg" ]; then echo "no package built"; exit 1; fi; \
	echo "installing $$pkg"; \
	$(PACMAN) -U --noconfirm "$$pkg"

install-all:
	$(MAKE) -C $(KOLLAGE_DIR) install
	$(MAKE) install

clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)
