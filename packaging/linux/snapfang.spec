# Run through scripts/package_rpm.sh, which sets the variables. RPM finds the libraries in the binary by itself.
%global debug_package %{nil}
%global __os_install_post %{nil}

Name: snapfang
Version: %{getenv:VERSION}
Release: %{getenv:RELEASE}
Summary: Take screenshots, mark them up, and record the screen
License: MIT
URL: https://github.com/dentolos19/snapfang
# The app only looks for this one after it started.
Requires: libvulkan.so.1()(64bit)
Recommends: (ffmpeg or ffmpeg-free)
Recommends: (gnome-screenshot or grim or maim or spectacle)
Recommends: glib2
Recommends: (gstreamer1 if (gnome-shell or plasma-workspace))
Recommends: (gstreamer1-plugin-openh264 if (gnome-shell or plasma-workspace))
Recommends: (gstreamer1-plugins-bad-free if (gnome-shell or plasma-workspace))
Recommends: (gstreamer1-plugins-good if (gnome-shell or plasma-workspace))
Recommends: (pipewire-gstreamer if (gnome-shell or plasma-workspace))
Recommends: mesa-vulkan-drivers
Recommends: wl-clipboard
Recommends: xclip
Suggests: gpu-screen-recorder
Suggests: wf-recorder
Suggests: xdotool

%description
Snapfang stays in the tray, copies every screenshot right away, and saves
everything to one folder.

%install
mkdir -p %{buildroot}
cp -a "$STAGE/." %{buildroot}

%files
%license /usr/share/licenses/snapfang/LICENSE
/usr/bin/snapfang
/usr/share/applications/snapfang.desktop
/usr/share/icons/hicolor/scalable/apps/snapfang.svg
/usr/share/metainfo/me.dennise.snapfang.metainfo.xml
