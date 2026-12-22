# D435 相机调试

在树莓派桌面终端运行，使用本机已安装的 librealsense2 和 OpenCV 4。

```bash
cd ~/UAV_deploy/RGBD
make
./rgbd
```

左侧是彩色图，右侧是对齐到彩色像素的深度图。红色近、蓝色远，显示范围为 0.2 至 5 米，两端颜色饱和，黑色表示无深度。点击任意一侧选择测量位置。按小写 s 保存，q 或 Esc 退出。运行时请关闭其他占用 D435 的程序。

Z 是沿相机光轴的深度，取白框内 11×11 像素的非零中位数。有效像素不足一半，或四分位距超过 0.1 米与第一四分位深度的 10% 两者中的较大值时，显示 N/A，记录为 0。请将框移到物体表面内部。valid 表示整张对齐图的非零比例，不能代表测量精度。

无桌面测试可运行 `./rgbd --test 120`。预热 30 帧后处理 120 组，并保存最后一组。每次保存生成一个 captures/时间戳 目录，包含 rgb.png、原始深度 depth_raw.png、对齐深度 depth_aligned.png、预览 preview.jpg 和参数 info.json。深度 PNG 为单通道 16 位，直接打开可能很暗。

在某次保存的目录中用 Python 读取彩色图坐标 (x, y) 对应的单像素深度。

```python
import json
import cv2
with open("info.json") as f:
    info = json.load(f)
z = cv2.imread("depth_aligned.png", cv2.IMREAD_UNCHANGED)
x, y = 320, 240
print(float(z[y, x]) * info["meters_per_unit"] if z[y, x] else None)
```
