# Debian/Ubuntu package.  From the build directory run:   cpack -G DEB
# (configure with -DCMAKE_INSTALL_PREFIX=/usr so files land in /usr/bin, /usr/share, ...)
#
# Library dependencies (libqt6widgets6, ...) are worked out automatically from the built binary
# by dpkg-shlibdeps, so the package depends on whatever Qt the build machine had. Build it on the
# oldest system you want to support (the CI workflow uses Ubuntu 22.04).

set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "chessclockadv")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_VENDOR "MarkRock69")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Advanced chess clock with stages and per-player time controls")
set(CPACK_PACKAGE_DESCRIPTION "A chess clock with game stages based on move count, a separate time control for each player, Fischer, Bronstein and Delay increments, time penalties, keyboard-driven play and loadable presets.")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_STRIP_FILES ON)

# Change the address if you want bug mail to reach you.
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "MarkRock69 <MarkRock69@users.noreply.github.com>")
set(CPACK_DEBIAN_PACKAGE_SECTION "games")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/MarkRock69/chess-clock")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")   # chessclockadv_<version>_<arch>.deb

include(CPack)
