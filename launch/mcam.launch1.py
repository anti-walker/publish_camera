from launch import LaunchDescription
from launch_ros.actions import Node
from launch.actions import ExecuteProcess

def generate_launch_description():
    return LaunchDescription([
        # 第一个GSCam节点 - 使用/tmp/gst_shm0
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node0',
            namespace='camera0',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm9 is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'camera0',
                'frame_id': 'camera0_frame',
            }],
            output='screen',
        ),
        
        # 第二个GSCam节点 - 使用/tmp/gst_shm1
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node1',
            namespace='camera1',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm1 is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'camera1',
                'frame_id': 'camera1_frame',
            }],
            output='screen',
        ),
        
        # 第三个GSCam节点 - 使用/tmp/gst_shm2
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node2',
            namespace='camera2',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm2 is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'camera2',
                'frame_id': 'camera2_frame',
            }],
            output='screen',
        ),

        # 第四个GSCam节点 - 使用/tmp/gst_shm3
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node3',
            namespace='camera3',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm3 is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'camera3',
                'frame_id': 'camera3_frame',
            }],
            output='screen',
        ),

        # 第五个GSCam节点 - 使用/tmp/gst_shm4
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node4',
            namespace='camera4',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm6 is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'camera4',
                'frame_id': 'camera4_frame',
            }],
            output='screen',
        ),

        # # 第六个GSCam节点 - 使用/tmp/gst_shm5
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node5',
            namespace='camera5',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm7 is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'camera5',
                'frame_id': 'camera5_frame',
            }],
            output='screen',
        ),
    ])