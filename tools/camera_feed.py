#!/usr/bin/env python3
"""
camera_feed.py —— 往 UL 客户端推图传流（模拟工业相机 / 赛事引擎）

帧格式（与客户端一致）：8 字节大端头 + 负载
    frame_no(2) | frag_index(2) | total_bytes(4)
负载两种都支持：
    - MJPEG：整帧 JPEG（以 FFD8 开头）→ 客户端走 QImage 解码
    - Annex-B：H.264 / H.265 裸流  → 客户端走 FFmpeg 解码

用法：
    # 1) MJPEG：先用 ffmpeg 把任意视频转成 jpg 序列，再推
    python camera_feed.py --mjpeg-dir frames/ --fps 30

    # 2) Annex-B：直接推 .h264 / .h265 文件
    python camera_feed.py --annexb stream.h265 --fps 30

    # 3) 只推一张静图（最快验证解码通路）
    python camera_feed.py --image test.jpg --fps 5

参数：--host 127.0.0.1 --port 3334 --chunk 1400
"""
import argparse
import os
import socket
import struct
import sys
import time


def frames_from_dir(path):
    exts = (".jpg", ".jpeg", ".png")
    files = sorted(f for f in os.listdir(path) if f.lower().endswith(exts))
    for name in files:
        with open(os.path.join(path, name), "rb") as fh:
            yield fh.read()


def frames_from_image(path):
    with open(path, "rb") as fh:
        data = fh.read()
    while True:
        yield data


def frames_from_annexb(path, fps):
    """按访问单元粗略切分：遇到下一个起始码就切一帧"""
    with open(path, "rb") as fh:
        data = fh.read()
    starts = []
    i = 0
    while True:
        j = data.find(b"\x00\x00\x01", i)
        if j < 0:
            break
        # 回退到 4 字节起始码
        if j >= 1 and data[j - 1] == 0:
            j -= 1
        starts.append(j)
        i = j + 4
    if not starts:
        starts = [0]
    starts.append(len(data))
    for k in range(len(starts) - 1):
        yield data[starts[k]:starts[k + 1]]


def send_frame(sock, addr, frame_no, payload, chunk):
    total = len(payload)
    frag = 0
    offset = 0
    while offset < total:
        piece = payload[offset:offset + chunk]
        header = struct.pack(">HHI", frame_no & 0xFFFF, frag & 0xFFFF, total)
        sock.sendto(header + piece, addr)
        offset += len(piece)
        frag += 1
    return frag


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=3334)
    ap.add_argument("--chunk", type=int, default=1400)
    ap.add_argument("--fps", type=float, default=30.0)
    ap.add_argument("--loop", action="store_true", help="循环播放")
    ap.add_argument("--mjpeg-dir", help="JPEG 帧目录")
    ap.add_argument("--image", help="单张图（循环推）")
    ap.add_argument("--annexb", help="H.264/H.265 Annex-B 文件")
    ap.add_argument("--limit", type=int, default=0, help="推多少帧后退出，0=不限")
    args = ap.parse_args()

    if args.image:
        gen = frames_from_image(args.image)
    elif args.mjpeg_dir:
        gen = frames_from_dir(args.mjpeg_dir)
    elif args.annexb:
        gen = frames_from_annexb(args.annexb, args.fps)
    else:
        ap.error("需要 --image / --mjpeg-dir / --annexb 之一")

    addr = (args.host, args.port)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    interval = 1.0 / max(1e-3, args.fps)

    frame_no = 0
    sent_bytes = 0
    started = time.time()
    print(f"[feed] -> {args.host}:{args.port} fps={args.fps} chunk={args.chunk}")

    while True:
        produced = 0
        for payload in gen:
            produced += 1
            t0 = time.time()
            frags = send_frame(sock, addr, frame_no, payload, args.chunk)
            frame_no += 1
            sent_bytes += len(payload)
            if frame_no % 30 == 0:
                elapsed = time.time() - started
                print(f"[feed] frame {frame_no} bytes {len(payload)} frags {frags} "
                      f"avg {sent_bytes / elapsed / 1024:.0f} KB/s")
            if args.limit and frame_no >= args.limit:
                print(f"[feed] done: {frame_no} frames, {sent_bytes} bytes")
                return
            sleep = interval - (time.time() - t0)
            if sleep > 0:
                time.sleep(sleep)
        if not args.loop:
            break
    print(f"[feed] done: {frame_no} frames, {sent_bytes} bytes")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\n[feed] stopped")
