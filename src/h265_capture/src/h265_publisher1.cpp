#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <sensor_msgs/msg/compressed_image.hpp>
#include <memory>
#include <iostream>
#include <string>

// 可能需要包含NVIDIA相关头文件，例如NvVideoEncoder等，这取决于你使用的具体编码API
// #include "nvvideoencoder.h"

// 使用GStreamer进行摄像头捕获和编码的方案
#include <gst/gst.h>
#include <gst/app/app.h>

class CsiH265EncoderNode : public rclcpp::Node
{
public:
    CsiH265EncoderNode() : Node("csi_h265_encoder_node")
    {
        // 声明参数
        this->declare_parameter("width", 3840);
        this->declare_parameter("height", 2160);
        this->declare_parameter("fps", 30);
        this->declare_parameter("topic_name", "csi_h265_video");
        
        // 获取参数
        int width = this->get_parameter("width").as_int();
        int height = this->get_parameter("height").as_int();
        int fps = this->get_parameter("fps").as_int();
        std::string topic_name = this->get_parameter("topic_name").as_string();
        
        // 创建发布者，发布压缩图像消息
        publisher_ = this->create_publisher<sensor_msgs::msg::CompressedImage>(
            topic_name, 10);
            
        RCLCPP_INFO(this->get_logger(), "CSI H.265 Encoder Node initialized");
        RCLCPP_INFO(this->get_logger(), "Publishing to topic: %s", topic_name.c_str());
        RCLCPP_INFO(this->get_logger(), "Resolution: %dx%d, FPS: %d", width, height, fps);
        
        // 初始化GStreamer
        gst_init(nullptr, nullptr);
        
        // 设置CSI摄像头管道
        setup_csi_camera_pipeline(width, height, fps);
    }
    
    ~CsiH265EncoderNode() {
        // 清理资源
        if (pipeline_) {
            gst_element_set_state(pipeline_, GST_STATE_NULL);
            gst_object_unref(pipeline_);
        }
    }
    
    void start_publishing() {
        // 启动管道
        GstStateChangeReturn ret = gst_element_set_state(pipeline_, GST_STATE_PLAYING);
        if (ret == GST_STATE_CHANGE_FAILURE) {
            RCLCPP_ERROR(this->get_logger(), "Failed to start GStreamer pipeline");
            return;
        }
        
        RCLCPP_INFO(this->get_logger(), "Started publishing H.265 video stream");
    }

private:
    void setup_csi_camera_pipeline(int width, int height, int fps) {
        // 创建GStreamer元素
        GstElement *source = gst_element_factory_make("nvarguscamerasrc", "source");
        GstElement *convert = gst_element_factory_make("nvvideoconvert", "convert");
        GstElement *encoder = gst_element_factory_make("nvv4l2h265enc", "encoder");
        GstElement *parse = gst_element_factory_make("h265parse", "parse");
        GstElement *appsink = gst_element_factory_make("appsink", "appsink");
        
        // 检查元素是否创建成功
        if (!source || !convert || !encoder || !parse || !appsink) {
            RCLCPP_ERROR(this->get_logger(), "Failed to create GStreamer elements");
            return;
        }
        
        // 创建管道
        pipeline_ = gst_pipeline_new("csi-camera-pipeline");
        if (!pipeline_) {
            RCLCPP_ERROR(this->get_logger(), "Failed to create GStreamer pipeline");
            return;
        }
        
        // 添加元素到管道
        gst_bin_add_many(GST_BIN(pipeline_), source, convert, encoder, parse, appsink, nullptr);
        
        // 设置元素属性
        g_object_set(G_OBJECT(source), "sensor-id", 0, nullptr); // 使用CSI摄像头0
        g_object_set(G_OBJECT(source), "wbmode", 1, nullptr); // 白平衡模式
        
        // 设置编码器属性
        g_object_set(G_OBJECT(encoder), "bitrate", 4000000, nullptr); // 4 Mbps比特率
        g_object_set(G_OBJECT(encoder), "maxperf-enable", 1, nullptr); // 启用最大性能
        g_object_set(G_OBJECT(encoder), "preset-level", 1, nullptr); // 编码器预设级别
        g_object_set(G_OBJECT(encoder), "profile", 1, nullptr); // 编码配置文件（Main Profile）
        
        // 设置appsink属性
        g_object_set(G_OBJECT(appsink), "emit-signals", TRUE, nullptr);
        g_object_set(G_OBJECT(appsink), "sync", FALSE, nullptr);
        g_signal_connect(appsink, "new-sample", G_CALLBACK(on_new_sample), this);
        
        // 链接元素
        if (!gst_element_link_many(source, convert, encoder, parse, appsink, nullptr)) {
            RCLCPP_ERROR(this->get_logger(), "Failed to link GStreamer elements");
            gst_object_unref(pipeline_);
            pipeline_ = nullptr;
            return;
        }
        
        RCLCPP_INFO(this->get_logger(), "GStreamer pipeline setup successfully");
    }
    
    static GstFlowReturn on_new_sample(GstElement *sink, gpointer user_data) {
        CsiH265EncoderNode *node = static_cast<CsiH265EncoderNode*>(user_data);
        
        // 获取样本
        GstSample *sample = gst_app_sink_pull_sample(GST_APP_SINK(sink));
        if (!sample) {
            return GST_FLOW_ERROR;
        }
        
        // 获取缓冲区
        GstBuffer *buffer = gst_sample_get_buffer(sample);
        if (!buffer) {
            gst_sample_unref(sample);
            return GST_FLOW_ERROR;
        }
        
        // 处理编码后的H.265数据
        GstMapInfo map;
        if (gst_buffer_map(buffer, &map, GST_MAP_READ)) {
            // 创建压缩图像消息
            auto msg = sensor_msgs::msg::CompressedImage();
            msg.format = "h265";
            msg.data.assign(map.data, map.data + map.size);
            
            // 发布消息
            node->publisher_->publish(msg);
            
            gst_buffer_unmap(buffer, &map);
        }
        
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }
    
    rclcpp::Publisher<sensor_msgs::msg::CompressedImage>::SharedPtr publisher_;
    GstElement *pipeline_ = nullptr;
};

int main(int argc, char * argv[])
{
    rclcpp::init(argc, argv);
    auto node = std::make_shared<CsiH265EncoderNode>();
    node->start_publishing();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}