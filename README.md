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
