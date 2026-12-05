#!/usr/bin/env bash
set -euo pipefail

MIN_CMAKE_VERSION="3.24.0"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CHECK_ONLY=0

for arg in "$@"; do
    case "$arg" in
        --check|-c)
            CHECK_ONLY=1
            ;;
        --help|-h)
            echo "Usage: $0 [--check]"
            echo "  (default)  Install/upgrade NungEngine build dependencies for the current OS"
            echo "  --check    Print tool version diagnostics without installing anything"
            exit 0
            ;;
        *)
            echo "Unknown option: $arg" >&2
            exit 2
            ;;
    esac
done

OS_NAME="$(uname -s)"
case "$OS_NAME" in
    MINGW*|MSYS*|CYGWIN*)
        echo "[NungEngine] Windows environment detected — forwarding to scripts/setup.ps1"
        PS_ARGS=()
        if [[ "$CHECK_ONLY" -eq 1 ]]; then
            PS_ARGS+=("-Check")
        fi
        exec powershell.exe -NoProfile -ExecutionPolicy Bypass -File "${SCRIPT_DIR}/setup.ps1" "${PS_ARGS[@]}"
        ;;
esac

version_ge() {
    local current="$1"
    local required="$2"
    [[ "$(printf '%s\n%s\n' "$required" "$current" | sort -V | head -n1)" == "$required" ]]
}

get_cmake_version() {
    if command -v cmake >/dev/null 2>&1; then
        cmake --version | head -n1 | sed -E 's/[^0-9]*([0-9]+\.[0-9]+(\.[0-9]+)?).*/\1/'
    fi
}

get_sdl3_version() {
    if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists sdl3 2>/dev/null; then
        pkg-config --modversion sdl3
    elif command -v brew >/dev/null 2>&1 && brew list --versions sdl3 >/dev/null 2>&1; then
        brew list --versions sdl3 | awk '{print $2}'
    fi
}

run_check() {
    local ok=0
    local git_ver="missing"
    local cxx_ver="missing"
    local cmake_ver="missing"
    local ninja_ver="missing"
    local pkg_ver="missing"

    if command -v git >/dev/null 2>&1; then
        git_ver="$(git --version | awk '{print $3}')"
    else
        ok=1
    fi

    if command -v c++ >/dev/null 2>&1; then
        cxx_ver="$(c++ --version | head -n1)"
    elif command -v g++ >/dev/null 2>&1; then
        cxx_ver="$(g++ --version | head -n1)"
    elif command -v clang++ >/dev/null 2>&1; then
        cxx_ver="$(clang++ --version | head -n1)"
    else
        ok=1
    fi

    local raw_cmake
    raw_cmake="$(get_cmake_version || true)"
    if [[ -n "$raw_cmake" ]]; then
        if version_ge "$raw_cmake" "$MIN_CMAKE_VERSION"; then
            cmake_ver="$raw_cmake (ok >= ${MIN_CMAKE_VERSION})"
        else
            cmake_ver="$raw_cmake (TOO OLD, need >= ${MIN_CMAKE_VERSION})"
            ok=1
        fi
    else
        ok=1
    fi

    if command -v ninja >/dev/null 2>&1; then
        ninja_ver="$(ninja --version)"
    else
        ok=1
    fi

    if command -v pkg-config >/dev/null 2>&1; then
        pkg_ver="$(pkg-config --version)"
    fi

    printf "\n=== NungEngine Environment Check (%s) ===\n" "$OS_NAME"
    printf "  %-12s : %s\n" "git" "$git_ver"
    printf "  %-12s : %s\n" "C++20" "$cxx_ver"
    printf "  %-12s : %s\n" "cmake" "$cmake_ver"
    printf "  %-12s : %s\n" "ninja" "$ninja_ver"
    printf "  %-12s : %s\n" "pkg-config" "$pkg_ver"

    if [[ "$OS_NAME" == "Darwin" ]]; then
        local clt_status="missing"
        if xcode-select -p >/dev/null 2>&1; then
            clt_status="$(xcode-select -p)"
        else
            ok=1
        fi
        local sdl3_ver
        sdl3_ver="$(get_sdl3_version || true)"
        if [[ -z "$sdl3_ver" ]]; then
            sdl3_ver="missing (CMake FetchContent fallback available)"
        fi
        printf "  %-12s : %s\n" "Xcode CLT" "$clt_status"
        printf "  %-12s : %s\n" "SDL3" "$sdl3_ver"
    fi
    printf "==========================================\n\n"
    return "$ok"
}

if [[ "$CHECK_ONLY" -eq 1 ]]; then
    run_check
    exit $?
fi

setup_macos() {
    if ! xcode-select -p >/dev/null 2>&1; then
        echo "[NungEngine] Xcode Command Line Tools not found. Launching installer..."
        xcode-select --install || true
        echo "[NungEngine] Complete the Xcode CLT installation dialog, then re-run ./scripts/setup.sh."
        exit 1
    fi

    if ! command -v brew >/dev/null 2>&1; then
        if [[ -x /opt/homebrew/bin/brew ]]; then
            eval "$(/opt/homebrew/bin/brew shellenv)"
        elif [[ -x /usr/local/bin/brew ]]; then
            eval "$(/usr/local/bin/brew shellenv)"
        else
            echo "[NungEngine] Installing Homebrew..."
            /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
            if [[ -x /opt/homebrew/bin/brew ]]; then
                eval "$(/opt/homebrew/bin/brew shellenv)"
            elif [[ -x /usr/local/bin/brew ]]; then
                eval "$(/usr/local/bin/brew shellenv)"
            fi
        fi
    fi

    local packages=(cmake ninja pkg-config sdl3)
    local to_install=()
    for pkg in "${packages[@]}"; do
        if ! brew list --formula "$pkg" >/dev/null 2>&1; then
            to_install+=("$pkg")
        fi
    done

    if [[ ${#to_install[@]} -gt 0 ]]; then
        echo "[NungEngine] Installing via Homebrew: ${to_install[*]}"
        brew install "${to_install[@]}"
    fi

    local current_cmake
    current_cmake="$(get_cmake_version || true)"
    if [[ -n "$current_cmake" ]] && ! version_ge "$current_cmake" "$MIN_CMAKE_VERSION"; then
        echo "[NungEngine] Upgrading CMake (${current_cmake} < ${MIN_CMAKE_VERSION})..."
        brew upgrade cmake
    fi
}

upgrade_linux_cmake() {
    echo "[NungEngine] CMake is older than ${MIN_CMAKE_VERSION}. Installing newer CMake..."
    if command -v apt-get >/dev/null 2>&1 && [[ -r /etc/os-release ]]; then
        # shellcheck disable=SC1091
        source /etc/os-release
        local codename="${VERSION_CODENAME:-}"
        if [[ "${ID:-}" == "ubuntu" && -n "$codename" ]]; then
            local sudo_cmd=()
            [[ "$EUID" -ne 0 ]] && command -v sudo >/dev/null 2>&1 && sudo_cmd=(sudo)
            "${sudo_cmd[@]}" apt-get update -y
            "${sudo_cmd[@]}" apt-get install -y ca-certificates gpg wget
            wget -O - https://apt.kitware.com/keys/kitware-archive-latest.asc 2>/dev/null \
                | gpg --dearmor - \
                | "${sudo_cmd[@]}" tee /usr/share/keyrings/kitware-archive-keyring.gpg >/dev/null
            echo "deb [signed-by=/usr/share/keyrings/kitware-archive-keyring.gpg] https://apt.kitware.com/ubuntu/ ${codename} main" \
                | "${sudo_cmd[@]}" tee /etc/apt/sources.list.d/kitware.list >/dev/null
            "${sudo_cmd[@]}" apt-get update -y
            "${sudo_cmd[@]}" apt-get install -y cmake
            return 0
        fi
    fi

    if command -v pipx >/dev/null 2>&1; then
        pipx install --force cmake
        export PATH="$HOME/.local/bin:$PATH"
        return 0
    fi

    if command -v python3 >/dev/null 2>&1; then
        python3 -m pip install --user --upgrade cmake
        export PATH="$HOME/.local/bin:$PATH"
        return 0
    fi

    echo "[NungEngine] Failed to auto-upgrade CMake. Please install CMake >= ${MIN_CMAKE_VERSION} manually." >&2
    exit 1
}

setup_linux() {
    local sudo_cmd=()
    if [[ "$EUID" -ne 0 ]]; then
        if command -v sudo >/dev/null 2>&1; then
            sudo_cmd=(sudo)
        else
            echo "[NungEngine] Root privileges or sudo required to install system packages." >&2
            exit 1
        fi
    fi

    if command -v apt-get >/dev/null 2>&1; then
        local apt_pkgs=(git build-essential cmake ninja-build pkg-config ca-certificates curl)
        local missing=()
        for pkg in "${apt_pkgs[@]}"; do
            if ! dpkg -s "$pkg" >/dev/null 2>&1; then
                missing+=("$pkg")
            fi
        done
        if [[ ${#missing[@]} -gt 0 ]]; then
            echo "[NungEngine] Installing via apt: ${missing[*]}"
            "${sudo_cmd[@]}" apt-get update -y
            "${sudo_cmd[@]}" apt-get install -y "${missing[@]}"
        fi
    elif command -v dnf >/dev/null 2>&1; then
        echo "[NungEngine] Ensuring packages via dnf..."
        "${sudo_cmd[@]}" dnf install -y git gcc-c++ cmake ninja-build pkgconf-pkg-config
    elif command -v pacman >/dev/null 2>&1; then
        echo "[NungEngine] Ensuring packages via pacman..."
        "${sudo_cmd[@]}" pacman -Sy --needed --noconfirm git base-devel cmake ninja pkgconf
    else
        echo "[NungEngine] Unsupported Linux package manager. Install git, C++20 compiler, cmake >= ${MIN_CMAKE_VERSION}, ninja manually." >&2
        exit 1
    fi

    local current_cmake
    current_cmake="$(get_cmake_version || true)"
    if [[ -z "$current_cmake" ]] || ! version_ge "$current_cmake" "$MIN_CMAKE_VERSION"; then
        upgrade_linux_cmake
    fi
}

case "$OS_NAME" in
    Darwin)
        setup_macos
        ;;
    Linux)
        setup_linux
        ;;
    *)
        echo "[NungEngine] Unsupported OS: $OS_NAME" >&2
        exit 1
        ;;
esac

if run_check; then
    echo "[NungEngine] Setup complete. Build with:"
    echo "  cmake --preset dev && cmake --build --preset dev && ctest --preset dev"
else
    echo "[NungEngine] Some requirements are still missing. Review the check output above." >&2
    exit 1
fi
