#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "$0")/.." && pwd)"
mode="${1:---all}"
export PYTHONDONTWRITEBYTECODE=1
case "${SKYRAIL_LANG:-zh}" in
    zh) english=0; output="$repo_root/build" ;;
    en) english=1; output="$repo_root/build/en" ;;
    *) echo "Set SKYRAIL_LANG to zh or en." >&2; exit 2 ;;
esac

usage() {
    echo "Usage: $0 [--all|--static|--firmware]" >&2
}

run_static_checks() (
    local test_dir
    test_dir="$(mktemp -d "${TMPDIR:-/tmp}/skyrail-dash.XXXXXX")"
    trap 'rm -rf -- "$test_dir"' EXIT
    bash tests/motion/run.sh
    compile() {
        local name="$1"
        shift
        "${CC:-cc}" -DSKYRAIL_EN="$english" -std=c11 -Wall -Wextra -Werror -O2 "tests/test_${name}.c" "$@" -o "$test_dir/$name"
        "$test_dir/$name"
    }
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -Imain \
        tests/test_settings.c main/settings.c -o "$test_dir/settings"
    "$test_dir/settings"
    for lang in 0 1; do
        "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -Imain -DSETTINGS_EN="$lang" \
            tests/test_settings_view.c main/settings_view.c -o "$test_dir/settings_view"
        "$test_dir/settings_view"
    done
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -Imain \
        -Itests/speaker_stubs -Itests/bsp_stubs -Icomponents/bsp/include \
        tests/test_speaker_worker.c main/speaker.c main/cues.c main/sfx.c -o "$test_dir/speaker_worker"
    "$test_dir/speaker_worker"
    compile game -Imain main/game.c
    compile sfx -Imain main/sfx.c
    compile speaker -Itests/audio_stubs -Icomponents/bsp/include -Icomponents/bsp/src components/bsp/src/bsp_es8311_sleep_check.c
    compile cues -Imain main/game.c main/cues.c main/sfx.c
    compile paint -Imain -Icomponents/bsp/src main/paint.c main/game.c components/bsp/src/bsp_display_rounding.c
    compile key_guard -Imain
    compile bsp_display_rounding -Icomponents/bsp/src components/bsp/src/bsp_display_rounding.c
    compile bsp_button -Itests/bsp_stubs -Icomponents/bsp/include
    compile bsp_battery -Itests/battery_stubs -Itests/bsp_stubs -Icomponents/bsp/include
    for suite in battery_profile key_wake_contract verify_firmware archive_firmware; do
        python3 "tests/test_${suite}.py"
    done
    echo "Host tests: PASS"
)

run_firmware_checks() (
    local validation_build_dir

    if ! command -v idf.py >/dev/null 2>&1; then
        echo "ERROR: idf.py is not available; activate ESP-IDF 5.5.3 first." >&2
        return 1
    fi

    validation_build_dir="$(mktemp -d /tmp/ai-passport-firmware.XXXXXX)"
    trap 'case "${validation_build_dir}" in /tmp/ai-passport-firmware.*) rm -rf -- "${validation_build_dir}" ;; esac' EXIT

    SDKCONFIG_DEFAULTS="${repo_root}/sdkconfig.defaults" \
        idf.py -B "${validation_build_dir}" \
        -D "SKYRAIL_EN=$english" -D "SDKCONFIG=${validation_build_dir}/sdkconfig" build
    idf.py -B "${validation_build_dir}" merge-bin \
        -o "${validation_build_dir}/FoloToy-AI-Passport-full.bin"
    python3 tools/verify_firmware.py "${validation_build_dir}"
    PYTHONDONTWRITEBYTECODE=1 python3 tools/archive_firmware.py create \
        "${validation_build_dir}" --archive-root "$output/firmware"
    mkdir -p "$output"
    install -m 0644 \
        "${validation_build_dir}/FoloToy-AI-Passport-full.bin" \
        "$output/FoloToy-AI-Passport-full.bin"
    echo "Firmware build: PASS"
)

cd "${repo_root}"
case "${mode}" in
    --all)
        run_static_checks
        run_firmware_checks
        ;;
    --static)
        run_static_checks
        ;;
    --firmware)
        run_firmware_checks
        ;;
    -h|--help)
        usage
        ;;
    *)
        usage
        exit 2
        ;;
esac
