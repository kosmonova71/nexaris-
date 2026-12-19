#!/bin/bash
source ./nexaris-env.sh
export WAYFIRE_PLUGIN_PATH=$PWD/local-rpms/usr/lib64/wayfire
export WAYFIRE_PLUGIN_XML_PATH=$PWD/stage/usr/share/wayfire/metadata
export WAYFIRE_DEFAULT_CONFIG_BACKEND=$PWD/local-rpms/usr/lib64/wayfire/libdefault-config-backend.so
export XDG_SESSION_TYPE=wayland
export XDG_CURRENT_DESKTOP=nexaris 
export WLR_BACKENDS=headless

TEST_HOME=$(mktemp -d /tmp/nexaris-wayland-test.XXXXXX)
export HOME=$TEST_HOME
export XDG_CONFIG_HOME=$TEST_HOME/.config
export XDG_CACHE_HOME=$TEST_HOME/.cache
mkdir -p $XDG_CONFIG_HOME/nexaris-session-manager
cp $PWD/stage/usr/share/nexaris-session-manager/wayfire.ini $XDG_CONFIG_HOME/nexaris-session-manager/wayfire.ini

LOG_FILE="$TEST_HOME/wayfire.log"
echo "Test home: $TEST_HOME"
echo "Log file: $LOG_FILE"

dbus-run-session -- bash -c '
    for p in /usr/libexec/at-spi-bus-launcher /usr/lib/at-spi-bus-launcher; do
        if [ -x "$p" ]; then "$p" & break; fi
    done
    exec wayfire -c "$1"
' _ "$XDG_CONFIG_HOME/nexaris-session-manager/wayfire.ini" >"$LOG_FILE" 2>&1 &

WAYFIRE_PID=$!
echo "Wayfire PID: $WAYFIRE_PID"
sleep 30
kill $WAYFIRE_PID 2>/dev/null
sleep 2
cat "$LOG_FILE" | tail -100