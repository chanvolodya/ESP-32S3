#!/usr/bin/env bash
# Kiểm tra và cài đặt môi trường phát triển cho project ESP-AI.
#
#   scripts/setup.sh            kiểm tra, thiếu gì thì cài
#   scripts/setup.sh --check    chỉ kiểm tra, không cài gì
#
# Hỗ trợ Ubuntu/Debian (apt). Distro khác: script chỉ kiểm tra và in tên gói cần cài.
# Có thể chạy lại nhiều lần: thứ gì đã có sẽ được bỏ qua.

set -euo pipefail

IDF_VERSION="v5.5"
IDF_TARGET="esp32s3"
IDF_PATH_DEFAULT="$HOME/esp/esp-idf"
IDF_DIR="${IDF_PATH:-$IDF_PATH_DEFAULT}"

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VENV_DIR="$ROOT_DIR/.venv"

# Gói hệ thống ESP-IDF cần (theo hướng dẫn cài đặt chính thức của Espressif cho Linux)
# + libcairo2 cho cairosvg.
APT_PACKAGES=(
  git wget flex bison gperf
  python3 python3-pip
  cmake ninja-build ccache
  libffi-dev libssl-dev dfu-util libusb-1.0-0
  libcairo2
)

CHECK_ONLY=0
[[ "${1:-}" == "--check" ]] && CHECK_ONLY=1

ok()   { printf '  \033[32m[OK]\033[0m    %s\n' "$*"; }
miss() { printf '  \033[31m[THIEU]\033[0m %s\n' "$*"; }
info() { printf '  \033[36m[..]\033[0m    %s\n' "$*"; }
warn() { printf '  \033[33m[!]\033[0m     %s\n' "$*"; }
step() { printf '\n\033[1m== %s ==\033[0m\n' "$*"; }

MISSING=0

# ---------------------------------------------------------------------------
step "1. Goi he thong (apt)"
if command -v dpkg >/dev/null 2>&1; then
  APT_MISSING=()
  for p in "${APT_PACKAGES[@]}"; do
    if dpkg -s "$p" >/dev/null 2>&1; then ok "$p"; else miss "$p"; APT_MISSING+=("$p"); fi
  done
  # venv: không kiểm tra theo tên gói (python3-venv / python3.X-venv khác nhau giữa các bản Ubuntu),
  # mà kiểm tra thực tế xem ensurepip có dùng được không.
  if ! python3 -m venv --without-pip "$(mktemp -d)/t" >/dev/null 2>&1 || \
     ! python3 -c "import ensurepip" >/dev/null 2>&1; then
    PYV="$(python3 -c 'import sys;print(f"{sys.version_info[0]}.{sys.version_info[1]}")')"
    miss "python${PYV}-venv (ensurepip)"
    APT_MISSING+=("python${PYV}-venv")
  fi
  if (( ${#APT_MISSING[@]} )); then
    MISSING=1
    if (( CHECK_ONLY )); then
      warn "Cai bang: sudo apt install -y ${APT_MISSING[*]}"
    else
      info "Cai: ${APT_MISSING[*]} (can mat khau sudo)"
      sudo apt-get update
      sudo apt-get install -y "${APT_MISSING[@]}"
    fi
  fi
else
  warn "Khong phai Ubuntu/Debian. Hay tu cai: ${APT_PACKAGES[*]}"
fi

# ---------------------------------------------------------------------------
step "2. Quyen cong serial (nhom dialout)"
if id -nG | grep -qw dialout; then
  ok "$USER thuoc nhom dialout"
elif id -nG "$USER" | grep -qw dialout; then
  warn "$USER da duoc them vao dialout nhung phien hien tai chua nhan."
  warn "DANG XUAT va DANG NHAP LAI (hoac tam thoi: sudo chmod a+rw /dev/ttyACM0)."
else
  miss "$USER chua thuoc nhom dialout"
  MISSING=1
  if (( CHECK_ONLY )); then
    warn "Chay: sudo usermod -aG dialout $USER  (roi dang xuat/dang nhap lai)"
  else
    sudo usermod -aG dialout "$USER"
    warn "Da them vao dialout. Can DANG XUAT va DANG NHAP LAI de co hieu luc."
  fi
fi

# ---------------------------------------------------------------------------
step "3. ESP-IDF $IDF_VERSION tai $IDF_DIR"
if [[ -f "$IDF_DIR/export.sh" ]]; then
  CUR="$(git -C "$IDF_DIR" describe --tags 2>/dev/null || echo unknown)"
  if [[ "$CUR" == "$IDF_VERSION"* ]]; then ok "ESP-IDF $CUR"; else warn "ESP-IDF dang la $CUR, project dung $IDF_VERSION"; fi
else
  miss "Chua co ESP-IDF"
  MISSING=1
  if (( ! CHECK_ONLY )); then
    info "Tai ESP-IDF $IDF_VERSION (vai tram MB)..."
    mkdir -p "$(dirname "$IDF_DIR")"
    git clone -b "$IDF_VERSION" --recursive --shallow-submodules --depth 1 \
      https://github.com/espressif/esp-idf.git "$IDF_DIR"
  fi
fi

# ---------------------------------------------------------------------------
step "4. Toolchain $IDF_TARGET + cmake/ninja + Python env cua ESP-IDF"
if [[ -f "$IDF_DIR/export.sh" ]]; then
  # Thử export trong subshell để kiểm tra toolchain đã cài chưa
  if ( . "$IDF_DIR/export.sh" >/dev/null 2>&1 && command -v xtensa-esp32s3-elf-gcc && command -v cmake && command -v ninja ) >/dev/null 2>&1; then
    ok "Toolchain, cmake, ninja san sang"
  else
    miss "Toolchain/cmake/ninja chua du"
    MISSING=1
    if (( ! CHECK_ONLY )); then
      info "Chay install.sh $IDF_TARGET..."
      "$IDF_DIR/install.sh" "$IDF_TARGET"
      # Trên Linux, install.sh không cài cmake/ninja của ESP-IDF; cài thêm để không phụ thuộc bản của hệ thống
      ( . "$IDF_DIR/export.sh" >/dev/null 2>&1 && python "$IDF_DIR/tools/idf_tools.py" install cmake ninja )
    fi
  fi
else
  warn "Bo qua (chua co ESP-IDF)"
fi

# ---------------------------------------------------------------------------
step "5. Python venv cua project ($VENV_DIR) theo requirements.txt"
if [[ -x "$VENV_DIR/bin/python" ]] && "$VENV_DIR/bin/python" -m pip install --dry-run -q -r "$ROOT_DIR/requirements.txt" 2>/dev/null | grep -q "Would install"; then
  miss "Thieu thu vien trong .venv"
  MISSING=1
  (( CHECK_ONLY )) || "$VENV_DIR/bin/pip" install -q -r "$ROOT_DIR/requirements.txt"
elif [[ -x "$VENV_DIR/bin/python" ]]; then
  ok ".venv du thu vien"
else
  miss "Chua co .venv"
  MISSING=1
  if (( ! CHECK_ONLY )); then
    python3 -m venv "$VENV_DIR"
    "$VENV_DIR/bin/pip" install -q --upgrade pip
    "$VENV_DIR/bin/pip" install -q -r "$ROOT_DIR/requirements.txt"
    ok "Da tao .venv va cai requirements.txt"
  fi
fi

# ---------------------------------------------------------------------------
step "6. Board ESP32-S3"
PORTS=$(ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null || true)
if [[ -n "$PORTS" ]]; then
  for p in $PORTS; do
    if [[ -r "$p" && -w "$p" ]]; then ok "$p (doc/ghi duoc)"; else warn "$p (chua co quyen, xem buoc 2)"; fi
  done
else
  warn "Khong thay board. Cam cap vao cong UART cua DevKitC-1."
fi

# ---------------------------------------------------------------------------
echo
if (( CHECK_ONLY )); then
  if (( MISSING )); then echo "Con thieu mot so muc. Chay 'scripts/setup.sh' (khong --check) de cai."; exit 1; fi
  echo "Moi thu da san sang."
else
  echo "Xong. Moi lan mo terminal moi, nap moi truong ESP-IDF bang:"
  echo "  . $IDF_DIR/export.sh"
fi
