#!/bin/bash

# 定义脚本路径
LASER_SCRIPT="./scripts/start_lidars.sh"
CAMERA_SCRIPT="./cam_ros22/h265_launch.sh"

# 检查脚本是否存在
if [ ! -f "$LASER_SCRIPT" ]; then
    echo "错误: 激光脚本 $LASER_SCRIPT 不存在!"
    exit 1
fi

if [ ! -f "$CAMERA_SCRIPT" ]; then
    echo "错误: 相机脚本 $CAMERA_SCRIPT 不存在!"
    exit 1
fi

# 赋予脚本执行权限
chmod +x "$LASER_SCRIPT"
chmod +x "$CAMERA_SCRIPT"

# 函数：在新终端中运行命令
run_in_terminal() {
    local command=$1
    local title=$2
    
    # 尝试不同的终端模拟器
    if command -v gnome-terminal &> /dev/null; then
        gnome-terminal --title="$title" -- bash -c "$command; exec bash"
    elif command -v konsole &> /dev/null; then
        konsole --title "$title" -e "$command; exec bash"
    elif command -v xterm &> /dev/null; then
        xterm -T "$title" -e "$command; exec bash" &
    elif command -v terminator &> /dev/null; then
        terminator -T "$title" -e "$command; exec bash" &
    else
        echo "错误: 未找到支持的终端模拟器，请手动启动脚本。"
        exit 1
    fi
}

# 在新终端启动激光脚本
echo "启动激光脚本..."
run_in_terminal "$LASER_SCRIPT" "激光控制终端"

# 短暂延迟，确保第一个终端启动完成
sleep 1

# 在新终端启动相机脚本
echo "启动相机脚本..."
run_in_terminal "$CAMERA_SCRIPT" "相机控制终端"

echo "所有脚本已启动"
    
