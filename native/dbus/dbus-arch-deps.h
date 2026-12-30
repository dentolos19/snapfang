// Fedora keeps this header of D-Bus in /usr/lib64, which package.blood may not name. The flags there find it elsewhere.
#if __has_include_next(<dbus/dbus-arch-deps.h>)
#include_next <dbus/dbus-arch-deps.h>
#elif __has_include("/usr/lib64/dbus-1.0/include/dbus/dbus-arch-deps.h")
#include "/usr/lib64/dbus-1.0/include/dbus/dbus-arch-deps.h"
#else
#error "Install the development files of D-Bus: dbus-devel, libdbus-1-dev, or dbus. The tray and the keys need them."
#endif
