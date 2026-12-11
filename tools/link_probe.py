#!/usr/bin/env python3
"""
link_probe.py —— 链路延迟探测（用于赛前检查自定义终端到赛事引擎的网络质量）

做三件事：
  1. TCP 连接赛事引擎端口（默认 3333），测握手往返
  2. 连续多次连接，给出最小值 / 平均值 / 抖动（评估链路稳定性）
  3. 可选：连上后保持订阅，统计每秒收到多少字节（需要 protobuf 解析时自行扩展）

用法：
    python link_probe.py --host 192.168.12.1 --port 3333 --count 10
"""
import argparse
import socket
import statistics
import time


def probe_once(host, port, timeout=2.0):
    t0 = time.perf_counter()
    try:
        with socket.create_connection((host, port), timeout=timeout):
            return (time.perf_counter() - t0) * 1000.0
    except OSError as exc:
        return -exc.errno if exc.errno else -1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=3333)
    ap.add_argument("--count", type=int, default=10)
    ap.add_argument("--interval", type=float, default=0.3)
    args = ap.parse_args()

    samples = []
    print(f"[probe] {args.host}:{args.port} x{args.count}")
    for i in range(args.count):
        rtt = probe_once(args.host, args.port)
        if rtt >= 0:
            samples.append(rtt)
            print(f"  #{i + 1:02d}  connect {rtt:6.2f} ms")
        else:
            print(f"  #{i + 1:02d}  FAILED (errno {int(-rtt)})")
        time.sleep(args.interval)

    if not samples:
        print("[probe] 全部失败：检查 IP / 端口 / 防火墙")
        return 1

    print("\n[probe] 结果")
    print(f"  成功     : {len(samples)}/{args.count}")
    print(f"  最小     : {min(samples):.2f} ms")
    print(f"  平均     : {statistics.mean(samples):.2f} ms")
    print(f"  最大     : {max(samples):.2f} ms")
    if len(samples) > 1:
        print(f"  抖动(σ)  : {statistics.pstdev(samples):.2f} ms")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
