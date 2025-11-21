#include <vector>
#include <string>
#include <fstream>
#include <memory>
#include <string>
#include <cstring>
#include <vector>
#include <thread>
#include <mutex>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <ctime>

#include <sensor_msgs/msg/image.hpp>
#include <rclcpp/rclcpp.hpp>
#include <yaml-cpp/yaml.h>

// GStreamer头文件
#include <gst/gst.h>
#include <gst/app/gstappsink.h>

// 摄像头配置结构体
struct CameraConfig {
    std::string device;
    int width;
    int height;
    int fps;
    int bitrate;
    std::string topic_name;
    std::string display_name;
};

// 全局设置结构体
struct GlobalSettings {
    bool low_latency_mode;
    bool drop_frames;
    int max_buffers;
    bool record_to_file;
    std::string record_directory;
    bool enable_performance_monitoring;
    double performance_log_interval;
};

// 配置解析器类
class ConfigParser {
public:
    ConfigParser(rclcpp::Node* node) : node_(node) {}
    
    bool loadConfig(const std::string& config_file_path) {
        try {
            // 检查文件是否存在
            std::ifstream file(config_file_path);
            if (!file.good()) {
                RCLCPP_ERROR(node_->get_logger(), "Config file not found: %s", config_file_path.c_str());
                return false;
            }
            
            // 加载YAML文件
            YAML::Node config = YAML::LoadFile(config_file_path);
            
            // 解析摄像头配置
            if (config["cameras"]) {
                for (const auto& camera_node : config["cameras"]) {
                    CameraConfig camera_config;
                    camera_config.device = camera_node["device"].as<std::string>();
                    camera_config.width = camera_node["width"].as<int>();
                    camera_config.height = camera_node["height"].as<int>();
                    camera_config.fps = camera_node["fps"].as<int>();
                    camera_config.bitrate = camera_node["bitrate"].as<int>();
                    camera_config.topic_name = camera_node["topic_name"].as<std::string>();
                    camera_config.display_name = camera_node["display_name"].as<std::string>();
                    
                    camera_configs_.push_back(camera_config);
                }
            }
            
            // 解析全局设置
            if (config["global_settings"]) {
                auto global_node = config["global_settings"];
                global_settings_.low_latency_mode = global_node["low_latency_mode"].as<bool>(true);
                global_settings_.drop_frames = global_node["drop_frames"].as<bool>(true);
                global_settings_.max_buffers = global_node["max_buffers"].as<int>(1);
                global_settings_.record_to_file = global_node["record_to_file"].as<bool>(false);
                global_settings_.record_directory = global_node["record_directory"].as<std::string>("/home/nvidia/video_recordings");
                global_settings_.enable_performance_monitoring = global_node["enable_performance_monitoring"].as<bool>(true);
                global_settings_.performance_log_interval = global_node["performance_log_interval"].as<double>(1.0);
            }
            
            RCLCPP_INFO(node_->get_logger(), "Loaded config from %s: %zu cameras configured", 
                       config_file_path.c_str(), camera_configs_.size());
            return true;
        } catch (const YAML::Exception& e) {
            RCLCPP_ERROR(node_->get_logger(), "Error parsing config file: %s", e.what());
            return false;
        }
    }
    
    const std::vector<CameraConfig>& getCameraConfigs() const {
        return camera_configs_;
    }
    
    const GlobalSettings& getGlobalSettings() const {
        return global_settings_;
    }

private:
    rclcpp::Node* node_;
    std::vector<CameraConfig> camera_configs_;
    GlobalSettings global_settings_;
};



// 性能监控结构体
struct PerformanceStats {
    uint64_t frame_count = 0;
    double total_latency = 0;
    double max_latency = 0;
    double min_latency = std::numeric_limits<double>::max();
    std::chrono::steady_clock::time_point last_print_time;
};

// 摄像头处理类
class CameraProcessor {
public:
    CameraProcessor(rclcpp::Node* node, const CameraConfig& config, const GlobalSettings& global_settings) 
        : node_(node), config_(config), global_settings_(global_settings), pipeline_(nullptr) {
        
        // 创建发布者
        publisher_ = node_->create_publisher<sensor_msgs::msg::Image>(config_.topic_name, 10);
        
        RCLCPP_INFO(node_->get_logger(), "Initializing camera: %s (%s)", 
                   config_.device.c_str(), config_.display_name.c_str());
        
        // 初始化GStreamer管道
        initPipeline();
    }
    
    ~CameraProcessor() {
        stop();
    }
    
    void start() {
        if (pipeline_) {
            GstStateChangeReturn ret = gst_element_set_state(pipeline_, GST_STATE_PLAYING);
            if (ret == GST_STATE_CHANGE_FAILURE) {
                RCLCPP_ERROR(node_->get_logger(), "Failed to start pipeline for camera: %s", config_.device.c_str());
            } else {
                RCLCPP_INFO(node_->get_logger(), "Started pipeline for camera: %s", config_.device.c_str());
            }
        }
    }
    
    void stop() {
        if (pipeline_) {
            gst_element_set_state(pipeline_, GST_STATE_NULL);
            gst_object_unref(pipeline_);
            pipeline_ = nullptr;
        }
    }
    
    void updatePerformanceStats(double latency) {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_.frame_count++;
        stats_.total_latency += latency;
        stats_.max_latency = std::max(stats_.max_latency, latency);
        stats_.min_latency = std::min(stats_.min_latency, latency);
    }
    
    void printPerformanceStats() {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        if (stats_.frame_count > 0) {
            double avg_latency = stats_.total_latency / stats_.frame_count;
            RCLCPP_INFO(node_->get_logger(), 
                       "Camera %s: FPS=%.1f, Latency: avg=%.2fms, min=%.2fms, max=%.2fms",
                       config_.display_name.c_str(), 
                       static_cast<double>(stats_.frame_count),
                       avg_latency, 
                       stats_.min_latency, 
                       stats_.max_latency);
            
            // 重置统计（除了最小延迟）
            stats_.frame_count = 0;
            stats_.total_latency = 0;
            stats_.max_latency = 0;
        }
    }
    
    std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        
        std::stringstream ss;
        ss << std::put_time(std::localtime(&in_time_t), "%Y%m%d_%H%M%S");
        return ss.str();
    }

private:
    void initPipeline() {
        // 创建GStreamer管道字符串
        std::string pipeline_str = createPipelineString();
        RCLCPP_DEBUG(node_->get_logger(), "GStreamer pipeline for %s: %s", 
                    config_.device.c_str(), pipeline_str.c_str());
        
        // 解析管道
        GError *error = NULL;
        pipeline_ = gst_parse_launch(pipeline_str.c_str(), &error);
        
        if (error) {
            RCLCPP_ERROR(node_->get_logger(), "Failed to parse pipeline for %s: %s", 
                        config_.device.c_str(), error->message);
            g_error_free(error);
            return;
        }
        
        // 获取appsink元素
        GstElement *sink = gst_bin_get_by_name(GST_BIN(pipeline_), "appsink");
        
        // 设置appsink属性
        g_object_set(G_OBJECT(sink), 
                    "emit-signals", TRUE, 
                    "sync", FALSE, 
                    "max-buffers", global_settings_.max_buffers,
                    "drop", global_settings_.drop_frames,
                    NULL);
        
        // 连接回调函数，传递this指针
        g_signal_connect(sink, "new-sample", G_CALLBACK(onNewSample), this);
    }
    
    std::string createPipelineString() {
        // std::string pipeline_str = 
        //     "v4l2src device=" + config_.device + " ! "
        //     "video/x-raw, format=UYVY, width=" + std::to_string(config_.width) + 
        //     ", height=" + std::to_string(config_.height) + 
        //     ", framerate=" + std::to_string(config_.fps) + "/1 ! "
        //     "nvvidconv ! "
        //     "video/x-raw(memory:NVMM), format=I420 ! "
        //     "nvv4l2h265enc bitrate=" + std::to_string(config_.bitrate);

        std::string timestamp = getCurrentTimestamp();
        std::string file_location = global_settings_.record_directory + "/" + 
                                  config_.display_name + "_" + timestamp + ".mkv";

        std::string pipeline_str = 
        "v4l2src device=" + config_.device + " ! "
        "video/x-raw, format=UYVY, width=" + std::to_string(config_.width) + 
        ", height=" + std::to_string(config_.height) + 
        ", framerate=" + std::to_string(config_.fps) + "/1 ! "
        "nvvidconv ! "
        "video/x-raw(memory:NVMM), format=I420 ! "
        "tee name=t ! "
        "queue ! nvv4l2h265enc bitrate=" + std::to_string(config_.bitrate) + " ! "
        "h265parse ! "
        "video/x-h265, stream-format=byte-stream ! "
        "appsink name=appsink "
        "t. ! queue ! nvv4l2h265enc bitrate=" + std::to_string(config_.bitrate) + " ! "
        "h265parse ! matroskamux ! filesink location=" + file_location
        ;
        
        // // 添加低延迟模式
        // if (global_settings_.low_latency_mode) {
        //     pipeline_str += " preset-level=1";
        // }
        
        // pipeline_str += " ! "
        //     "h265parse ! "
        //     "video/x-h265, stream-format=byte-stream ! ";
        
        // // 添加录制功能
        // if (global_settings_.record_to_file) {
        //     
            // std::string filename = global_settings_.record_directory + "/" + 
            //                       config_.display_name + "_" + timestamp + ".mkv";
            
        //     pipeline_str += "tee name=t ! "
        //         "queue ! appsink name=appsink "
        //         "t. ! queue ! matroskamux ! filesink location=" + filename;
        // } else {
        //     pipeline_str += "appsink name=appsink";
        // }

        std::cout << pipeline_str << std::endl;
        
        return pipeline_str;
    }
    
    static GstFlowReturn onNewSample(GstElement *sink, gpointer user_data) {
        CameraProcessor *processor = static_cast<CameraProcessor*>(user_data);
        auto start_time = std::chrono::steady_clock::now();
        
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
            msg->header.stamp = processor->node_->now();
            msg->header.frame_id = "camera_" + processor->config_.device;
            msg->height = 1;  // 编码数据不是图像，所以高度设为1
            msg->width = map.size;  // 数据大小作为宽度
            msg->encoding = "h265";
            msg->is_bigendian = false;
            msg->step = map.size;  // 一行数据的大小
            msg->data.resize(map.size);
            
            // 复制数据
            std::memcpy(msg->data.data(), map.data, map.size);
            
            // 发布消息
            processor->publisher_->publish(*msg);
            
            // 取消映射
            gst_buffer_unmap(buffer, &map);
        }
        
        gst_sample_unref(sample);
        
        // 计算处理延迟
        auto end_time = std::chrono::steady_clock::now();
        double latency = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();
        
        // 更新性能统计
        processor->updatePerformanceStats(latency);
        
        return GST_FLOW_OK;
    }
    
    rclcpp::Node* node_;
    CameraConfig config_;
    GlobalSettings global_settings_;
    rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr publisher_;
    GstElement *pipeline_;
    PerformanceStats stats_;
    std::mutex stats_mutex_;
};

class MultiCameraPublisher : public rclcpp::Node
{
public:
    MultiCameraPublisher() : Node("multi_camera_publisher"), config_parser_(this)
    {
        // 声明参数
        this->declare_parameter("config_file", "config/camera_config.yaml");
        
        // 获取参数值
        std::string config_file = this->get_parameter("config_file").as_string();
        
        // 加载配置文件
        if (!config_parser_.loadConfig(config_file)) {
            RCLCPP_ERROR(this->get_logger(), "Failed to load config file: %s", config_file.c_str());
            return;
        }
        
        // 初始化GStreamer
        gst_init(NULL, NULL);
        
        // 获取配置
        auto camera_configs = config_parser_.getCameraConfigs();
        auto global_settings = config_parser_.getGlobalSettings();
        
        // 创建摄像头处理器
        for (const auto& config : camera_configs) {
            auto processor = std::make_shared<CameraProcessor>(this, config, global_settings);
            cameras_.push_back(processor);
            
            RCLCPP_INFO(this->get_logger(), "Configured camera: %s -> %s", 
                       config.device.c_str(), config.topic_name.c_str());
        }
        
        // 启动所有摄像头
        for (auto& camera : cameras_) {
            camera->start();
        }
        
        // 启动性能监控定时器
        if (global_settings.enable_performance_monitoring) {
            performance_timer_ = this->create_wall_timer(
                std::chrono::duration<double>(global_settings.performance_log_interval),
                std::bind(&MultiCameraPublisher::logPerformanceStats, this));
        }
        
        RCLCPP_INFO(this->get_logger(), "Multi-camera publisher started with %zu cameras", cameras_.size());
    }
    
    ~MultiCameraPublisher() override
    {
        // 停止所有摄像头
        for (auto& camera : cameras_) {
            camera->stop();
        }
    }

private:
    void logPerformanceStats() {
        RCLCPP_INFO(this->get_logger(), "=== Performance Statistics ===");
        for (auto& camera : cameras_) {
            camera->printPerformanceStats();
        }
        RCLCPP_INFO(this->get_logger(), "=============================");
    }
    
    ConfigParser config_parser_;
    std::vector<std::shared_ptr<CameraProcessor>> cameras_;
    rclcpp::TimerBase::SharedPtr performance_timer_;
};

int main(int argc, char * argv[])
{
    rclcpp::init(argc, argv);
    auto node = std::make_shared<MultiCameraPublisher>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}