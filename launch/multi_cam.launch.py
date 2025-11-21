from launch import LaunchDescription
from launch.actions import IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
import os

def generate_launch_description():
    ld = LaunchDescription()

    # 1. 在这里维护所有相机的参数表 —— 想加相机直接往 dict 里塞
    CAM_CONFIGS = {
        0: {
            'camera_idx': '0',
            'shm_path':   '/tmp/gst_shm0',
            'width':      '320',
            'height':     '240',
            'fps':        '30',
            'format':     'BGR',
            'frame_id':   'cam0_link',
            'topic':      '/cam0/image_raw',
        },
        # 1: {
        #     'camera_idx': '1',
        #     'shm_path':   '/tmp/cam1_shm',
        #     'width':      '640',
        #     'height':     '480',
        #     'fps':        '30',
        #     'format':     'RGB',
        #     'frame_id':   'cam1_link',
        #     'topic':      '/cam1/image_raw',
        # },
        # 1: {
        #     'camera_idx': '1',
        #     'shm_path':   '/tmp/cam1_shm',
        #     'width':      '640',
        #     'height':     '480',
        #     'fps':        '30',
        #     'format':     'RGB',
        #     'frame_id':   'cam1_link',
        #     'topic':      '/cam1/image_raw',
        # },
        # 1: {
        #     'camera_idx': '1',
        #     'shm_path':   '/tmp/cam1_shm',
        #     'width':      '640',
        #     'height':     '480',
        #     'fps':        '30',
        #     'format':     'RGB',
        #     'frame_id':   'cam1_link',
        #     'topic':      '/cam1/image_raw',
        # },
        # 1: {
        #     'camera_idx': '1',
        #     'shm_path':   '/tmp/cam1_shm',
        #     'width':      '640',
        #     'height':     '480',
        #     'fps':        '30',
        #     'format':     'RGB',
        #     'frame_id':   'cam1_link',
        #     'topic':      '/cam1/image_raw',
        # },
        # 1: {
        #     'camera_idx': '1',
        #     'shm_path':   '/tmp/cam1_shm',
        #     'width':      '640',
        #     'height':     '480',
        #     'fps':        '30',
        #     'format':     'RGB',
        #     'frame_id':   'cam1_link',
        #     'topic':      '/cam1/image_raw',
        # },
    }

    # 2. 根据字典自动为每台相机 Include cam.launch.py
    base_dir = os.path.dirname(__file__)
    for cam_id, cfg in CAM_CONFIGS.items():
        ld.add_action(
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(
                    os.path.join(base_dir, 'cam.launch.py')),
                launch_arguments={
                    k: str(v) for k, v in cfg.items()  # 一键展开
                }.items()
            )
        )
    return ld
