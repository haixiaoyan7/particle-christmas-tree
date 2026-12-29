# Solstice · 星落成树

`solstice.mp4` 是 20 秒的横版成片（1920×1080，60 fps，H.264 + AAC 立体声）。`preview.png` 为第 11.75 秒的画面。两者都是输出文件，重新渲染不需要它们。

在 Linux / WSL 下使用支持 OpenMP 的 g++、Python 3 和带 libx264 的 FFmpeg。配乐合成需要 NumPy 和 SciPy。进入本目录后运行：

```bash
python3 render.py                                # 重新生成 solstice.mp4
python3 render.py --still 11.75                  # 生成 preview.png
python3 render.py --silent -o silent.mp4         # 无声版
python3 render.py --fps 30 -o solstice-30.mp4    # 30 fps 版
```

同名输出文件会被覆盖。帧直接传给 FFmpeg，不需要保存中间图片。使用 `OMP_NUM_THREADS=2 python3 render.py` 可以限制渲染器的并行度。

## 代码

- `tree.cpp`：用三维点构造松枝、螺旋灯带和树顶星，进行透视投影、景深与运动模糊处理。天空、山脉、飘雪、冰面倒影及光晕均由数学函数生成。
- `score.py`：用振荡器、噪声和合成混响生成 6/8 拍的原创配乐。第 5 秒和第 16⅔ 秒的钟声与星光爆发同步。
- `render.py`：编译渲染器、生成音轨并编码视频。不读取外部图片、模型、纹理或音频素材。
