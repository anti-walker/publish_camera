from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node

def generate_launch_description():
    # 1. 声明可配置参数
    return LaunchDescription([
        DeclareLaunchArgument('camera_idx', default_value='0'),
        DeclareLaunchArgument('width',      default_value='320'),
        DeclareLaunchArgument('height',     default_value='240'),
        DeclareLaunchArgument('fps',        default_value='30'),
        DeclareLaunchArgument('format',     default_value='RGB'),
        DeclareLaunchArgument('shm_path',   default_value='/tmp/cam0_shm'),
        DeclareLaunchArgument('frame_id',   default_value='camera_link'),
        DeclareLaunchArgument('topic',      default_value='/cam/image_raw'),

        # 2. 启动 gscam 节点
        Node(
            package='gscam',
            executable='gscam_node',
            name=['cam', LaunchConfiguration('camera_idx'), '_gscam'],  # 节点名可区分
            output='screen',
            parameters=[{
                'gscam_config':
                    [
                        'shmsrc socket-path=',
                        LaunchConfiguration('shm_path'),
                        ' ! video/x-raw,format=',
                        LaunchConfiguration('format'),
                        ',width=',
                        LaunchConfiguration('width'),
                        ',height=',
                        LaunchConfiguration('height'),
                        ',framerate=',
                        LaunchConfiguration('fps'),
                        '/1 ! appsink'
                    ],
                'frame_id': LaunchConfiguration('frame_id'),
            }],
            remappings=[('/image_raw', LaunchConfiguration('topic'))],
        ),
    ])
