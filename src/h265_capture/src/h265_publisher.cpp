#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <memory>
#include <string>
#include <cstring>

// GStreamer头文件
#include <gst/gst.h>
#include <gst/app/gstappsink.h>

class H265Publisher : public rclcpp::Node
{
public:
  H265Publisher() : Node("h265_publisher")
  {
    // 声明参数
    this->declare_parameter("device", "/dev/video0");
    this->declare_parameter("width", 3840);
    this->declare_parameter("height", 2160);
    this->declare_parameter("fps", 30);
    this->declare_parameter("bitrate", 5000000);
    
    // 获取参数值
    std::string device = this->get_parameter("device").as_string();
    int width = this->get_parameter("width").as_int();
    int height = this->get_parameter("height").as_int();
    int fps = this->get_parameter("fps").as_int();
    int bitrate = this->get_parameter("bitrate").as_int();
    
    device = "/dev/video0";
    width = 3840;
    height = 2160;
    fps = 30;
    bitrate = 5000000;
    
    // 创建图像发布者
    publisher_ = this->create_publisher<sensor_msgs::msg::Image>("camera/image_h265", 10);
    
    RCLCPP_INFO(this->get_logger(), "Starting H265 publisher with device: %s", device.c_str());
    
    // 初始化GStreamer
    gst_init(NULL, NULL);
    
    // 创建GStreamer管道
    std::string pipeline_str = createPipelineString(device, width, height, fps, bitrate);
    RCLCPP_INFO(this->get_logger(), "GStreamer pipeline: %s", pipeline_str.c_str());
    
    // 解析管道
    GError *error = NULL;
    pipeline_ = gst_parse_launch(pipeline_str.c_str(), &error);
    
    if (error) {
      RCLCPP_ERROR(this->get_logger(), "Failed to parse pipeline: %s", error->message);
      g_error_free(error);
      return;
    }
    
    // 获取appsink元素
    GstElement *sink = gst_bin_get_by_name(GST_BIN(pipeline_), "appsink");
    
    // 设置appsink属性
    g_object_set(G_OBJECT(sink), 
                 "emit-signals", TRUE, 
                 "sync", FALSE, 
                 NULL);
    g_signal_connect(sink, "new-sample", G_CALLBACK(onNewSample), this);
    
    // 开始播放
    GstStateChangeReturn ret = gst_element_set_state(pipeline_, GST_STATE_PLAYING);
    if (ret == GST_STATE_CHANGE_FAILURE) {
      RCLCPP_ERROR(this->get_logger(), "Failed to start pipeline");
      gst_object_unref(pipeline_);
      pipeline_ = NULL;
      return;
    }
    
    RCLCPP_INFO(this->get_logger(), "H265 publisher node started successfully");
  }
  
  ~H265Publisher() override
  {
    if (pipeline_) {
      gst_element_set_state(pipeline_, GST_STATE_NULL);
      gst_object_unref(pipeline_);
    }
  }

private:
  std::string createPipelineString(const std::string& device, int width, int height, int fps, int bitrate)
  {
    // std::string pipeline_str = 
    //   "v4l2src device=" + device + " ! "
    //   "video/x-raw, format=UYVY, width=" + std::to_string(width) + 
    //   ", height=" + std::to_string(height) + 
    //   ", framerate=" + std::to_string(fps) + "/1 ! "
    //   "nvvidconv ! "
    //   "video/x-raw(memory:NVMM), format=I420 ! "
    //   "nvv4l2h265enc bitrate=" + std::to_string(bitrate) + " ! "
    //   "h265parse ! "
    //   "video/x-h265, stream-format=byte-stream ! "
    //   "appsink name=appsink" 
    //   ;
    std::string pipeline_str = 
    "v4l2src device=" + device + " ! "
    "video/x-raw, format=UYVY, width=" + std::to_string(width) + 
    ", height=" + std::to_string(height) + 
    ", framerate=" + std::to_string(fps) + "/1 ! "
    "nvvidconv ! "
    "video/x-raw(memory:NVMM), format=I420 ! "
    "tee name=t ! "
    "queue ! nvv4l2h265enc bitrate=" + std::to_string(bitrate) + " ! "
    "h265parse ! "
    "video/x-h265, stream-format=byte-stream ! "
    "appsink name=appsink "
    "t. ! queue ! nvv4l2h265enc bitrate=" + std::to_string(bitrate) + " ! "
    "h265parse ! matroskamux ! filesink location=recording.mkv";

    std::cout << pipeline_str << std::endl;
    
    return pipeline_str;
  }
  
  static GstFlowReturn onNewSample(GstElement *sink, gpointer user_data)
  {
    H265Publisher *node = static_cast<H265Publisher*>(user_data);
    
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
    
    // 映射缓冲区
    GstMapInfo map;
    if (gst_buffer_map(buffer, &map, GST_MAP_READ)) {
      // 创建ROS2图像消息
      auto msg = std::make_shared<sensor_msgs::msg::Image>();
      msg->header.stamp = node->now();
      msg->header.frame_id = "camera";
      msg->height = 1;  // 编码数据不是图像，所以高度设为1
      msg->width = map.size;  // 数据大小作为宽度
      msg->encoding = "h265";
      msg->is_bigendian = false;
      msg->step = map.size;  // 一行数据的大小
      msg->data.resize(map.size);
      
      // 复制数据
      std::memcpy(msg->data.data(), map.data, map.size);
      
      // 发布消息
      node->publisher_->publish(*msg);
      
      // 取消映射
      gst_buffer_unmap(buffer, &map);
    }
    
    gst_sample_unref(sample);
    return GST_FLOW_OK;
  }
  
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr publisher_;
  GstElement *pipeline_ = nullptr;
};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<H265Publisher>();
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}