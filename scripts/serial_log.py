#!/usr/bin/env python3
"""Đọc log serial của board trong N giây.

Mặc định KHÔNG reset board: DTR và RTS được thả (deassert) trước khi mở cổng.
Mạch auto-reset của DevKitC dùng hai đường này, nên mở cổng theo kiểu mặc định
của pyserial có thể reset ESP32 giữa lúc đang truyền I2C và làm OLED bị kẹt SDA.

    .venv/bin/python scripts/serial_log.py               # đọc 10 giây, không reset
    .venv/bin/python scripts/serial_log.py -t 20 --reset # reset rồi đọc 20 giây
"""
import argparse
import sys
import time

import serial


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("-p", "--port", default="/dev/ttyACM0")
    ap.add_argument("-b", "--baud", type=int, default=115200)
    ap.add_argument("-t", "--seconds", type=float, default=10.0)
    ap.add_argument("--reset", action="store_true", help="reset board qua RTS truoc khi doc")
    args = ap.parse_args()

    s = serial.Serial()
    s.port = args.port
    s.baudrate = args.baud
    s.timeout = 0.2
    s.dtr = False  # đặt trước open() để không tạo xung reset
    s.rts = False
    s.open()

    if args.reset:
        s.rts = True   # EN = thấp -> reset
        time.sleep(0.1)
        s.rts = False

    end = time.time() + args.seconds
    while time.time() < end:
        data = s.read(4096)
        if data:
            sys.stdout.write(data.decode(errors="replace"))
            sys.stdout.flush()
    s.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
