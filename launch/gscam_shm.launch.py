from launch import LaunchDescription
from launch_ros.actions import Node

def generate_launch_description():
    return LaunchDescription([
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_shm',
            output='screen',
            parameters=[{
                # 与主进程 shmsink 完全对应
                'gscam_config':
                    'shmsrc socket-path=/tmp/video_socket ! '
                    'video/x-raw,format=RGB,width=320,height=240,framerate=30/1 ! '
                    'appsink',
                'frame_id': 'camera_frame',
            }],
            remappings=[
                ('/image_raw', '/camera/image_raw'),   # 可改发布话题名
            ],
        ),
    ])
