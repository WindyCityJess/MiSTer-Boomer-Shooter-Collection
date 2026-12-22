#!/bin/bash
# Copyright (c) 2022-2026 José Manuel Barroso Galindo <theypsilon@gmail.com>

# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.

# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.

# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

# You can download the latest version of this tool from:
# https://github.com/theypsilon/Update_All_MiSTer
#
# update_all_check_first.sh: copy of update_all.sh with a review step before launch
# (helper: Scripts/.config/update_all_check_first/ucf.py). Created 2026-11-25.

set -euo pipefail

reset_update_all_tty() {
    local current_tty
    if ! current_tty="$(tty 2>/dev/null)" ; then
        return
    fi

    if [[ "${current_tty}" != "/dev/tty2" ]] ; then
        return
    fi

    stty sane 2>/dev/null || true
    stty echo icanon isig iexten opost onlcr 2>/dev/null || true
    printf '\033[?25h'
}

prepare_update_all_tty() {
    reset_update_all_tty
    local current_tty
    if ! current_tty="$(tty 2>/dev/null)" ; then
        return
    fi

    if [[ "${current_tty}" != "/dev/tty2" ]] ; then
        return
    fi

    printf '\033c\033[?25h'
}

prepare_update_all_tty

# CHECK FIRST 1.2.5: one copy at a time. Two copies (the script started again while the first one still showed a
# menu) both drew on tty2 and read the same keys: menus mixed into each other ("not drawing menus correctly",
# 2026-12-09), and both would have gone on to run Update All. The first copy's PID is kept in /tmp (gone after a
# reboot); a copy whose PID is not a running update_all_check_first.sh any more (a crash) is no reason to stop.
UCF_PIDFILE="/tmp/update_all_check_first.pid"
if [ -s "${UCF_PIDFILE}" ] ; then
    UCF_OTHER="$(cat "${UCF_PIDFILE}" 2>/dev/null || true)"
    if [ -n "${UCF_OTHER}" ] && [ "${UCF_OTHER}" != "$$" ] && \
       grep -qsa "update_all_check_first" "/proc/${UCF_OTHER}/cmdline" ; then
        echo
        echo "Update All - Check First is already running (process ${UCF_OTHER})."
        echo "Finish or exit that one first. This copy stops here: nothing was changed."
        sleep 8
        exit 0
    fi
fi
echo "$$" > "${UCF_PIDFILE}"
ucf_release() { [ "$(cat "${UCF_PIDFILE}" 2>/dev/null)" = "$$" ] && rm -f "${UCF_PIDFILE}" ; reset_update_all_tty ; }
trap ucf_release EXIT INT TERM HUP

LOCATION_STR="${LOCATION_STR:-/media/fat}"
RUN_TOOL_PATH="/tmp/update_all.sh"
LAUNCHER_ERRORS="/tmp/ua_launcher_errors.log"
REMOTE_TOOL_URL="https://raw.githubusercontent.com/theypsilon/Update_All_MiSTer/master/dont_download2.sh"
LATEST_TOOL_PATH="${LOCATION_STR}/Scripts/.config/update_all/update_all.pyz"
MIRROR_FILE_PATH="${LOCATION_STR}/Scripts/update_all.mirror"
CACERT_PEM_0="/etc/ssl/certs/cacert.pem"
CACERT_PEM_1="${LOCATION_STR}/Scripts/.config/downloader/cacert.pem"
CACERT_PEM_INSTALL_URL="https://curl.se/ca/cacert.pem"
CACERT_PEM_SIG_URL="https://curl.se/ca/cacert.pem.sha256"
NTP_SERVERS=(
    "time.apple.com"
    "time.amazonaws.cn"
    "ntp.ntsc.ac.cn"
    "cn.pool.ntp.org"
    "ntp.aliyun.com"
    "ntp.tencent.com"
    "ntp.rt.ru"
)

# MIRROR SETUP
if [ -s "${MIRROR_FILE_PATH}" ] ; then
    TEMP_MIRROR_TOOL_URL=$(grep -o '"mirror_tool_url"[[:space:]]*:[[:space:]]*"[^"]*"' "${MIRROR_FILE_PATH}" | cut -d'"' -f4 || true)
    TEMP_MIRROR_ID=$(grep -o '"mirror_id"[[:space:]]*:[[:space:]]*"[^"]*"' "${MIRROR_FILE_PATH}" | cut -d'"' -f4 || true)
    TEMP_EXTRA_NTP_SERVERS=$(grep -o '"extra_ntp_servers"[[:space:]]*:[[:space:]]*"[^"]*"' "${MIRROR_FILE_PATH}" | cut -d'"' -f4 || true)

    if [ -n "${TEMP_MIRROR_TOOL_URL}" ] && [ -n "${TEMP_MIRROR_ID}" ] ; then
        export MIRROR_TOOL_URL="${TEMP_MIRROR_TOOL_URL}"
        export MIRROR_ID="${TEMP_MIRROR_ID}"
        REMOTE_TOOL_URL="${MIRROR_TOOL_URL}"
    else
        echo "WARNING: ${MIRROR_FILE_PATH} is invalid."
        echo "         Please replace it with a valid mirror file."
        echo "         Falling back to default download source."
        echo
    fi

    if [ -n "${TEMP_EXTRA_NTP_SERVERS}" ] ; then
        EXTRA_NTP_SERVERS=()
        IFS=',' read -ra EXTRA_NTP_SERVERS <<< "${TEMP_EXTRA_NTP_SERVERS// /}" || true
        NTP_SERVERS=("${EXTRA_NTP_SERVERS[@]}" "${NTP_SERVERS[@]}")
    fi
fi

# NTP SETUP
CURRENT_YEAR="$(date +%Y 2>>"${LAUNCHER_ERRORS}" || true)"
if ! [[ "${CURRENT_YEAR}" =~ ^[0-9]+$ ]] ; then
    CURRENT_YEAR=0
fi
if (( 10#${CURRENT_YEAR} < 2000 )) ; then
    NTP_CONF="/etc/ntp.conf"
    for server in "${NTP_SERVERS[@]}"; do
        if ! grep -qF "${server}" "${NTP_CONF}"; then
            { echo "server $server iburst" >> "${NTP_CONF}" ; } 2>>"${LAUNCHER_ERRORS}" || true
        fi
    done
    NTP_PID="/var/run/ntpd.pid"
    { start-stop-daemon -K -p "${NTP_PID}" ; } 2>>"${LAUNCHER_ERRORS}" || true
    rm -f "${NTP_PID}" 2>>"${LAUNCHER_ERRORS}" || true
    { start-stop-daemon -S -q -p "${NTP_PID}" -x "/usr/sbin/ntpd" -- -g -p "${NTP_PID}" ; } 2>>"${LAUNCHER_ERRORS}" || true
    connected=0
    for ((i=1; i<=10; i++)); do
        set +e
        ntpq_output="$(ntpq -c "rv 0" 2>&1)"
        NTPQ_RET=$?
        set -e
        if [[ ${NTPQ_RET} -ne 0 ]] || grep -qiE "connection refused|sync_unspec" <<< "${ntpq_output}" ; then
            echo "ntpq[${NTPQ_RET}]: ${ntpq_output}" >> "${LAUNCHER_ERRORS}" || true
            printf "."
            sleep 3
        else
            connected=1
            break
        fi
    done
    printf "\n"
    if (( connected )); then
        echo "Date and time is:"
        date 2>>"${LAUNCHER_ERRORS}" || echo "Unable to print current date."
        echo
    elif [[ "${CURL_SSL:-}" != "--insecure" ]] ; then
        echo "Unable to sync."
        echo "Please, try again later."
        exit 1
    fi
fi

# CERTS SETUP
check_pem_shape() {
    awk '
        /^-----BEGIN CERTIFICATE-----$/ {depth++; begin++; next}
        /^-----END CERTIFICATE-----$/   {if (depth == 0) exit 1; depth--; end++}
        END {exit !(begin > 0 && begin == end && depth == 0)}
    ' "$1" >/dev/null 2>&1
}
if check_pem_shape "${CACERT_PEM_1}" ; then
    export SSL_CERT_FILE="${CACERT_PEM_1}"
elif check_pem_shape "${CACERT_PEM_0}" ; then
    export SSL_CERT_FILE="${CACERT_PEM_0}"
elif [[ "${CURL_SSL:-}" != "--insecure" ]] ; then
    set +e
    curl "${REMOTE_TOOL_URL}" > /dev/null 2>&1
    CURL_RET=$?
    set -e

    case $CURL_RET in
      0)
        ;;
      *)
        if ! which dialog > /dev/null 2>&1 ; then
            echo "ERROR: CURL returned error code ${CURL_RET}."
            exit $CURL_RET
        fi

        set +e
        dialog --keep-window --title "Bad Certificates" --defaultno \
            --yesno "CA certificates need to be fixed, do you want me to fix them?\n\nNOTE: This operation will delete files at /etc/ssl/certs" \
            7 65
        DIALOG_RET=$?
        set -e

        if [[ "${DIALOG_RET}" != "0" ]] ; then
            echo "No secure connection is possible without fixing the certificates."
            echo "Please fix the certificates and try again."
            exit 1
        fi

        RO_ROOT="false"
        if mount | grep "on / .*[(,]ro[,$]" -q ; then
            RO_ROOT="true"
        fi
        [ "${RO_ROOT}" == "true" ] && mount / -o remount,rw
        rm -f /etc/ssl/certs/* 2>>"${LAUNCHER_ERRORS}" || true
        echo
        echo "Installing cacert.pem from ${CACERT_PEM_INSTALL_URL}"
        curl --insecure --location -o /tmp/cacert.pem "${CACERT_PEM_INSTALL_URL}"
        curl --insecure --location -o /tmp/cacert.pem.sha256 "${CACERT_PEM_SIG_URL}"

        DOWNLOAD_SHA256=$(cat /tmp/cacert.pem.sha256 | awk '{print $1}')
        CALCULATED_SHA256=$(sha256sum /tmp/cacert.pem | awk '{print $1}')

        if [[ "${DOWNLOAD_SHA256}" == "${CALCULATED_SHA256}" ]]; then
            mv /tmp/cacert.pem "${CACERT_PEM_0}"
            sync
        else
            echo "Checksum validation for downloaded CA certificate failed."
            echo "Please try again later."
            exit 0
        fi

        [ "${RO_ROOT}" == "true" ] && mount / -o remount,ro

        export SSL_CERT_FILE="${CACERT_PEM_0}"
        ;;
    esac
fi

# LAUNCHER
download_file() {
    local DOWNLOAD_PATH="${1}"
    local DOWNLOAD_URL="${2}"
    set +e
    curl ${CURL_SSL:-} --silent --fail --location -o "${DOWNLOAD_PATH}" "${DOWNLOAD_URL}"
    local CMD_RET=$?
    set -e

    case ${CMD_RET} in
        0)
            return
            ;;
        60|77|35|51|58|59|82|83)
            echo
            echo "Could not establish a secure connection."
            echo "There may be a problem with the certificates."
            echo "Please check the certificates and try again."
            exit 1
            ;;
        *)
            echo ; echo "No internet connection, please try again later."
            exit 1
            ;;
    esac
}

rm -f ${RUN_TOOL_PATH} 2>>"${LAUNCHER_ERRORS}" || true

if [ -s "${LATEST_TOOL_PATH}" ] ; then
    cp "${LATEST_TOOL_PATH}" "${RUN_TOOL_PATH}"
else
    echo "${REMOTE_TOOL_URL}" ; echo
    download_file "${RUN_TOOL_PATH}" "${REMOTE_TOOL_URL}"
fi

# CHECK FIRST (added): review new cores/scripts before Update All installs anything.
# New items are installed only when picked; the rest go into the downloader.ini filter.
UCF_HELPER="${LOCATION_STR}/Scripts/.config/update_all_check_first/ucf.py"
if [ ! -s "${UCF_HELPER}" ] ; then
    echo "Check First helper is missing: ${UCF_HELPER}"
    echo "Update All was NOT run."
    exit 1
fi
set +e
python3 "${UCF_HELPER}"
UCF_RET=$?
set -e
if [[ ${UCF_RET} -eq 1 ]] ; then
    clear ; echo "Cancelled - nothing was installed or blocked." ; exit 0
elif [[ ${UCF_RET} -ne 0 ]] ; then
    echo "Check First failed - Update All was NOT run." ; exit 1
fi
clear

# CHECK FIRST (added 2026-12-21, 1.4.0): files changed by hand on this card (ucf.py --watch <file>): which of them
# are as recorded now, so that after Update All the ones this run replaced can be named.
set +e
python3 "${UCF_HELPER}" --watched-before
set -e

echo "Launching Update All" ; echo
chmod +x "${RUN_TOOL_PATH}"

set +e
${RUN_TOOL_PATH} "$@"
UA_RET=$?
set -e

if [[ ${UA_RET} -eq 2 ]] && [ -s "${LATEST_TOOL_PATH}" ] ; then
    cp "${LATEST_TOOL_PATH}" "${RUN_TOOL_PATH}"
    set +e
    ${RUN_TOOL_PATH} --continue
    UA_RET=$?
    set -e
fi

# CHECK FIRST (added): take the deferred items back out of the filter so they are offered again
# next run. Nothing was installed for them, so nothing is deleted. If this is skipped (reboot,
# power loss), ucf.py releases them at the start of the next run.
set +e
python3 "${UCF_HELPER}" --release-deferred
set -e

# CHECK FIRST (added 2026-12-08): Downloader puts the released dnk-*_YYYYMMDD.rbf cores back next to the newer
# builds made for this MiSTer. The menu loads the newest one anyway; the older ones are moved out of the menu to
# /media/fat/cores_superseded so _Other shows one core of each. A filter can't do it: those cores share their tags
# with the games' programs and menu entries, and Downloader deletes what a filter excludes.
set +e
for UCF_DIR in "${LOCATION_STR}/_Other/dnk" "${LOCATION_STR}/_Other" ; do
    for UCF_BASE in $(ls "${UCF_DIR}"/*_20[0-9][0-9][0-9][0-9][0-9][0-9].rbf 2>/dev/null | sed -E 's/_[0-9]{8}\.rbf$//' | sort -u) ; do
        UCF_NEWEST="$(ls "${UCF_BASE}"_20[0-9]*.rbf | sort | tail -1)"
        for UCF_OLD in "${UCF_BASE}"_20[0-9]*.rbf ; do
            if [ "${UCF_OLD}" != "${UCF_NEWEST}" ] ; then
                mkdir -p "${LOCATION_STR}/cores_superseded"
                mv -f "${UCF_OLD}" "${LOCATION_STR}/cores_superseded/" && echo "Older core moved out of the menu: ${UCF_OLD##*/}"
            fi
        done
    done
done
set -e

# CHECK FIRST (added 2026-12-18): a Pinedra update puts Pinedra Collection's own launcher back, without the
# collection's entries' pictures. The collection's kit on the card (shared/Hybrid_MiSTer/pinedra/collection_launcher,
# copied to pinedra/cores.d/collection_launcher) installs its launcher for the new release again and checks the
# rest; it says what needs a hand when there is no launcher built for that release yet or the core changed.
UCF_PND_KIT="${LOCATION_STR}/pinedra/cores.d/collection_launcher/install_on_ss1.sh"
if [ -f "${UCF_PND_KIT}" ] ; then
    echo ; echo "Pinedra Collection: the collection's launcher and pictures"
    set +e
    sh "${UCF_PND_KIT}" 2>&1 | tee /tmp/ucf_pinedra_kit.log
    set -e
    echo
fi

# CHECK FIRST (added 2026-12-21, 1.4.0): the watched files this run replaced or removed. Last, so it stays on the
# screen; nothing is put back, the change is made again by hand.
set +e
python3 "${UCF_HELPER}" --watched-after
set -e

if [[ ${UA_RET} -ne 0 ]] ; then
    echo -e "Update All failed!\n"
    exit 1
fi

rm -f ${RUN_TOOL_PATH} 2>>"${LAUNCHER_ERRORS}" || true

exit 0
