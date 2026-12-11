
## 链路诊断 / 相机联调

左上角诊断 HUD：

```
FPS 30  CPU 18%  延迟 12ms  MJPEG 丢0  MQ 42/s  最后 120ms
```

| 字段 | 含义 |
|---|---|
| 延迟 | 单帧「收齐 → 解码出图」耗时（ms） |
| MJPEG / H.264/H.265 | 当前实际解码格式 |
| 丢 N | 分片重组超时被丢弃的帧数 |
| MQ N/s | MQTT 每秒消息数（0 = 服务器没发数据） |
| 最后 Nms | 距最近一条 MQTT 消息的时间 |

图传支持两种负载（同一 8 字节头：帧号2 / 分片序号2 / 总字节4，大端）：

- H.264 / H.265 Annex-B 裸流 → FFmpeg 解码
- 整帧 JPEG（MJPEG，工业相机常见）→ QImage 解码

### tools/link_probe.py —— 链路延迟

```bash
python tools/link_probe.py --host 192.168.12.1 --port 3333 --count 10
```

输出最小/平均/最大 RTT 与抖动，用于判断网络是否稳定。

### tools/camera_feed.py —— 模拟相机推流

```bash
# 单张图循环（最快验证解码通路）
python tools/camera_feed.py --image test.jpg --fps 15 --loop

# JPEG 帧序列
python tools/camera_feed.py --mjpeg-dir frames/ --fps 30

# H.264 / H.265 裸流
python tools/camera_feed.py --annexb stream.h265 --fps 30
```

参数：`--host`（默认 127.0.0.1）、`--port`（默认 3334）、`--chunk`（默认 1400）。
