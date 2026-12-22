# uav_deploy
micoAir + grad-nav

## MicoAir  
nbpi的ip:192.168.2.58

启动相机节点  
`ros2 launch realsense2_camera mvd35_d430_launch.py`

查看ros2话题  
`ros2 topic list`

显示图像帧率  
`ros2 topic hz /camera/D430/infra1/image_rect_raw`  

通过运行launch文件声明参数  
```
ros2 launch realsense2_camera mvd35_d430_launch.py \
    enable_color:=true \
    enable_depth:=true \
    enable_infra1:=true \
    enable_infra2:=true \
    enable_sync:=true \
    rgb_camera.color_profile:=640,480,30 \
    depth_module.depth_profile:=640,480,30 \
    pointcloud.enable:=true \
    pointcloud.ordered_pc:=false \
    align_depth.enable:=true \
    publish_tf:=true
```  

## Grad-Nav  
- [x] 3DGS构建实验室场景  
- [x] 自定义场景+自定义任务，训练策略模型  
- [x] 仿真与实物部署  

### 3DGS场景构建  
#### 总览
预期场景：两个木箱平排，后方一把椅子  
任务： UAV从左中右三条线路，飞到椅子上方悬停  
| 任务 | 中文指令 | 英文指令 |
|---|---|---|
| Task 1 | 从两个木箱之间穿过，飞到椅子上方 | Fly between the two wooden boxes and hover above the chair. |
| Task 2 | 从两个木箱的左侧绕过，飞到椅子上方 | Fly around the left side of the boxes and hover above the chair. |
| Task 3 | 从两个木箱的右侧绕过，飞到椅子上方 | Fly around the right side of the boxes and hover above the chair. |  

```
                         场地后方
┌──────────────────────────────────────────────┐
│                                              │
│  Tag 0               Tag 1             Tag 2 │
│                                              │
│                     ┌──────┐                 │
│                     │ 椅子 │                  │
│                     └──────┘                 │
│                        G                     │
│                ↗       ↑       ↖             │
│               ↑        ↑        ↑            │
│               ↑        ↑        ↑            │
│         ┌────────┐          ┌────────┐       │
│ Tag 3   │        │          │        │ Tag 4 │
│         │ 木箱 A │          │ 木箱 B │         │
│         │        │          │        │       │
│         └────────┘          └────────┘       │
│               ↑        ↑        ↑            │
│                ↖       ↑       ↗             │
│                        S                     │
│  Tag 5                                 Tag 6 │
│                                              │
└──────────────────────────────────────────────┘
                         场地前方
```  
其中：
- S：无人机初始位置。
- G：椅子上方的目标悬停位置。
- 木箱A、B：两个固定障碍物。
- Tag 0～6：辅助定位及场景坐标对齐的视觉标记

#### 建立坐标系  
人为定义一个固定的世界坐标系  
```
x轴正方向：从起点朝向椅子  
y轴正方向：面向椅子时的左侧
z轴正方向：垂直向上
定义原点：无人机起始位置正下方的地面点
```  

#### 测量数据  
以世界坐标系为参考系，测量木箱的中心位置  
场地长度, 宽度, 高度, 木箱的长宽高, 三条通道的宽度, 椅子的大致尺寸, 椅子中心的xy坐标, 椅子最高点