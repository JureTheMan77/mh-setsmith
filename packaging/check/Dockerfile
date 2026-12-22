# A desktop system without its desktop, to run the AppImage on: Ubuntu 22.04 or Debian 12 under Xvfb and Weston.
# Run it through packaging/check-appimage.sh, which passes the base image and whether it has GTK 3.
ARG BASE
FROM $BASE

# packages as the distributions had them at this time, from their snapshot servers; apt checks the signature of the
# archive, so the servers' certificates, for which the base images have no authorities, need no check
# - the libraries the AppImage leaves to the system, all of them part of the distributions' desktop installations
# - a font, the X server with the tools for its windows, the Wayland compositor, and curl for the list below
ARG SNAPSHOT=20261215T000000Z
RUN printf '%s\n' 'Acquire::Check-Valid-Until "false";' 'Acquire::https::Verify-Peer "false";' \
        > /etc/apt/apt.conf.d/99snapshot \
    && for list in /etc/apt/sources.list /etc/apt/sources.list.d/*.sources; do \
        if [ -f "$list" ]; then \
            sed -i -e "s|http://\(archive\|security\).ubuntu.com/ubuntu/|https://snapshot.ubuntu.com/ubuntu/$SNAPSHOT/|" \
                -e "s|http://deb.debian.org/\([a-z-]*\)|http://snapshot.debian.org/archive/\1/$SNAPSHOT|" "$list"; \
        fi; \
    done \
    && apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        libopengl0 libglx0 libegl1 libx11-6 libx11-xcb1 libxcb1 libwayland-client0 libfontconfig1 libfreetype6 \
        libexpat1 libgpg-error0 zlib1g libstdc++6 libglib2.0-0 \
        fonts-dejavu-core xvfb x11-utils imagemagick weston ca-certificates curl \
    && rm -r /var/lib/apt/lists

# the libraries an AppImage may expect from the system, by the AppImage project
RUN curl -fsSL -o /usr/local/share/excludelist \
        https://raw.githubusercontent.com/AppImageCommunity/pkg2appimage/15a64c20dc23a0154622ba25829364323903b6b5/excludelist \
    && echo "50db0f894f34b169c47a5cbc0c17dbab61e9edebca5bc8269a1e6ac1bf4bdad9  /usr/local/share/excludelist" | sha256sum -c -

# a session bus and Python for portal.py
RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends dbus python3-gi \
    && rm -r /var/lib/apt/lists

# GTK 3 with GTK=yes, for Qt's GTK theme plugin of the AppImage; before the change below, which apt would undo
ARG GTK=no
RUN if [ "$GTK" = yes ]; then \
        apt-get update \
        && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends libgtk-3-0 \
        && rm -r /var/lib/apt/lists; \
    fi
# the bus starts only for a user with a name, which check.sh gives the uid of the host
RUN chmod a+w /etc/passwd

ENV LANG=C.UTF-8
COPY portal.py /usr/local/bin/portal.py
COPY check.sh /usr/local/bin/setsmith-check
CMD ["setsmith-check"]
