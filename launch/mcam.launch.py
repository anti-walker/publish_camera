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
            namespace='cam_8M_wa_front',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm_8M_wa_front is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'cam_8M_wa_front',
                'frame_id': 'camera0_frame',
            }],
            output='screen',
        ),
        
        # 第二个GSCam节点 - 使用/tmp/gst_shm1
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node1',
            namespace='cam_8M_pt_front',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm_8M_pt_front is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'cam_8M_pt_front',
                'frame_id': 'camera1_frame',
            }],
            output='screen',
        ),
        
        # 第三个GSCam节点 - 使用/tmp/gst_shm2
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node2',
            namespace='cam_3M_front',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm_3M_front is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'cam_3M_front',
                'frame_id': 'camera2_frame',
            }],
            output='screen',
        ),

        # 第四个GSCam节点 - 使用/tmp/gst_shm3
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node3',
            namespace='cam_3M_rear',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm_3M_rear is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'cam_3M_rear',
                'frame_id': 'camera3_frame',
            }],
            output='screen',
        ),

        # 第五个GSCam节点 - 使用/tmp/gst_shm4
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node4',
            namespace='cam_3M_left',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm_3M_left is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'cam_3M_left',
                'frame_id': 'camera4_frame',
            }],
            output='screen',
        ),

        # # 第六个GSCam节点 - 使用/tmp/gst_shm5
        Node(
            package='gscam',
            executable='gscam_node',
            name='gscam_node5',
            namespace='cam_3M_right',
            parameters=[{
                'gscam_config': 'shmsrc socket-path=/tmp/gst_shm_3M_right is-live=true ! video/x-raw,format=BGR,width=320,height=240,framerate=30/1 ! videoconvert',
                'camera_name': 'cam_3M_right',
                'frame_id': 'camera5_frame',
            }],
            output='screen',
        ),
    ])
