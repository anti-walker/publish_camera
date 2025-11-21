
#include <vector>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <cstring>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <ctime>
#include <condition_variable>
#include <queue>

#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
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
    int rotation;
    bool flip_horizontal;
    bool flip_vertical;
    std::string pipeline_str;
};

// 全局设置结构体
struct GlobalSettings {
    // 性能优化选项
    bool low_latency_mode;
    bool drop_frames;
    int max_buffers;
    
    // 录制选项
    bool record_to_file;
    std::string record_directory;
    int max_recording_size;
    int max_recording_time;
    
    // 监控选项
    bool enable_performance_monitoring;
    double performance_log_interval;
    
    // 高级编码选项
    std::string encoding_preset;
    int gop_size;
    std::string rate_control;
    
    // 系统选项
    int gpu_id;
    std::string priority;
    
    // 故障恢复选项
    bool auto_restart;
    int max_restart_attempts;
    double restart_delay;
    
    // 日志选项
    std::string log_level;
    bool enable_file_logging;
    std::string log_directory;
    int max_log_size;
    int max_log_files;
};

// 摄像头组配置
struct CameraGroup {
    std::string name;
    std::vector<std::string> cameras;
    std::string sync_mode;
    double sync_tolerance;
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
                    camera_config.pipeline_str = camera_node["pipeline_str"].as<std::string>();
                    
                    // 可选参数
                    camera_config.rotation = camera_node["rotation"] ? camera_node["rotation"].as<int>() : 0;
                    camera_config.flip_horizontal = camera_node["flip_horizontal"] ? camera_node["flip_horizontal"].as<bool>() : false;
                    camera_config.flip_vertical = camera_node["flip_vertical"] ? camera_node["flip_vertical"].as<bool>() : false;
                    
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
                global_settings_.record_directory = global_node["record_directory"].as<std::string>("/home/nvidia/recordings");
                global_settings_.max_recording_size = global_node["max_recording_size"].as<int>(1024);
                global_settings_.max_recording_time = global_node["max_recording_time"].as<int>(3600);
                
                global_settings_.enable_performance_monitoring = global_node["enable_performance_monitoring"].as<bool>(true);
                global_settings_.performance_log_interval = global_node["performance_log_interval"].as<double>(2.0);
                
                global_settings_.encoding_preset = global_node["encoding_preset"].as<std::string>("high-quality");
                global_settings_.gop_size = global_node["gop_size"].as<int>(30);
                global_settings_.rate_control = global_node["rate_control"].as<std::string>("cbr");
                
                global_settings_.gpu_id = global_node["gpu_id"].as<int>(0);
                global_settings_.priority = global_node["priority"].as<std::string>("normal");
                
                global_settings_.auto_restart = global_node["auto_restart"].as<bool>(true);
                global_settings_.max_restart_attempts = global_node["max_restart_attempts"].as<int>(3);
                global_settings_.restart_delay = global_node["restart_delay"].as<double>(2.0);
                
                global_settings_.log_level = global_node["log_level"].as<std::string>("info");
                global_settings_.enable_file_logging = global_node["enable_file_logging"].as<bool>(true);
                global_settings_.log_directory = global_node["log_directory"].as<std::string>("/home/nvidia/logs");
                global_settings_.max_log_size = global_node["max_log_size"].as<int>(50);
                global_settings_.max_log_files = global_node["max_log_files"].as<int>(5);
            }
            
            // 解析摄像头组配置
            if (config["camera_groups"]) {
                for (const auto& group_node : config["camera_groups"]) {
                    CameraGroup group;
                    group.name = group_node["name"].as<std::string>();
                    
                    if (group_node["cameras"]) {
                        for (const auto& camera : group_node["cameras"]) {
                            group.cameras.push_back(camera.as<std::string>());
                        }
                    }
                    
                    group.sync_mode = group_node["sync_mode"].as<std::string>("software");
                    group.sync_tolerance = group_node["sync_tolerance"].as<double>(0.033);
                    
                    camera_groups_.push_back(group);
                }
            }
            
            // 解析主题重映射
            if (config["topic_remapping"]) {
                for (const auto& remap_node : config["topic_remapping"]) {
                    for (const auto& it : remap_node) {
                        topic_remapping_[it.first.as<std::string>()] = it.second.as<std::string>();
                    }
                }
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
    
    const std::vector<CameraGroup>& getCameraGroups() const {
        return camera_groups_;
    }
    
    const std::map<std::string, std::string>& getTopicRemapping() const {
        return topic_remapping_;
    }

private:
    rclcpp::Node* node_;
    std::vector<CameraConfig> camera_configs_;
    GlobalSettings global_settings_;
    std::vector<CameraGroup> camera_groups_;
    std::map<std::string, std::string> topic_remapping_;
};



// 性能监控结构体
struct PerformanceStats {
    std::atomic<uint64_t> frame_count{0};
    std::atomic<double> total_latency{0};
    std::atomic<double> max_latency{0};
    std::atomic<double> min_latency{std::numeric_limits<double>::max()};
    std::chrono::steady_clock::time_point last_print_time;
};

// 线程安全队列
template<typename T>
class ThreadSafeQueue {
public:
    void push(T value) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(std::move(value));
        condition_.notify_one();
    }
    
    bool try_pop(T& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            return false;
        }
        value = std::move(queue_.front());
        queue_.pop();
        return true;
    }
    
    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }

private:
    mutable std::mutex mutex_;
    std::queue<T> queue_;
    std::condition_variable condition_;
};

// 摄像头处理类
class CameraProcessor {
public:
    CameraProcessor(rclcpp::Node* node, const CameraConfig& config, const GlobalSettings& global_settings) 
        : node_(node), config_(config), global_settings_(global_settings), 
          pipeline_(nullptr), is_running_(false), restart_attempts_(0) {
        
        // 应用主题重映射
        std::string actual_topic = config_.topic_name;
        // auto& remapping = node->get_parameter("topic_remapping").as_string_map();
        // if (remapping.find(config_.topic_name) != remapping.end()) {
        //     actual_topic = remapping[config_.topic_name];
        // }
        
        // 创建发布者
        publisher_ = node_->create_publisher<sensor_msgs::msg::Image>(actual_topic, 10);
        
        RCLCPP_INFO(node_->get_logger(), "Initializing camera: %s (%s) -> %s", 
                   config_.device.c_str(), config_.display_name.c_str(), actual_topic.c_str());
    }
    
    ~CameraProcessor() {
        stop();
    }
    
    bool start() {
        if (is_running_) {
            return true;
        }
        
        // 初始化GStreamer管道
        if (!initPipeline()) {
            RCLCPP_ERROR(node_->get_logger(), "Failed to initialize pipeline for camera: %s", config_.device.c_str());
            return false;
        }
        
        // 启动管道
        GstStateChangeReturn ret = gst_element_set_state(pipeline_, GST_STATE_PLAYING);
        if (ret == GST_STATE_CHANGE_FAILURE) {
            RCLCPP_ERROR(node_->get_logger(), "Failed to start pipeline for camera: %s", config_.device.c_str());
            return false;
        }
        
        is_running_ = true;
        restart_attempts_ = 0;
        
        // 启动处理线程
        processing_thread_ = std::thread(&CameraProcessor::processingLoop, this);
        
        RCLCPP_INFO(node_->get_logger(), "Started camera: %s", config_.display_name.c_str());
        return true;
    }
    
    void stop() {
        if (!is_running_) {
            return;
        }
        
        is_running_ = false;
        
        // 等待处理线程结束
        if (processing_thread_.joinable()) {
            processing_thread_.join();
        }
        
        // 停止管道
        if (pipeline_) {
            gst_element_set_state(pipeline_, GST_STATE_NULL);
            gst_object_unref(pipeline_);
            pipeline_ = nullptr;
        }
        
        RCLCPP_INFO(node_->get_logger(), "Stopped camera: %s", config_.display_name.c_str());
    }
    
    void restart() {
        if (restart_attempts_ >= global_settings_.max_restart_attempts) {
            RCLCPP_ERROR(node_->get_logger(), "Max restart attempts reached for camera: %s", config_.display_name.c_str());
            return;
        }
        
        RCLCPP_WARN(node_->get_logger(), "Restarting camera: %s (attempt %d/%d)", 
                   config_.display_name.c_str(), restart_attempts_ + 1, global_settings_.max_restart_attempts);
        
        stop();
        std::this_thread::sleep_for(std::chrono::duration<double>(global_settings_.restart_delay));
        
        if (start()) {
            RCLCPP_INFO(node_->get_logger(), "Successfully restarted camera: %s", config_.display_name.c_str());
        } else {
            restart_attempts_++;
            RCLCPP_ERROR(node_->get_logger(), "Failed to restart camera: %s", config_.display_name.c_str());
        }
    }
    
    // void updatePerformanceStats(double latency) {
    //     stats_.frame_count++;
    //     stats_.total_latency += latency;
        
    //     double current_max = stats_.max_latency.load();
    //     while (latency > current_max && 
    //            !stats_.max_latency.compare_exchange_weak(current_max, latency)) {
    //         // 循环直到成功更新最大值
    //     }
        
    //     double current_min = stats_.min_latency.load();
    //     while (latency < current_min && 
    //            !stats_.min_latency.compare_exchange_weak(current_min, latency)) {
    //         // 循环直到成功更新最小值
    //     }
    // }
    
    void printPerformanceStats() {
        uint64_t frame_count = stats_.frame_count.load();
        if (frame_count > 0) {
            double total_latency = stats_.total_latency.load();
            double max_latency = stats_.max_latency.load();
            double min_latency = stats_.min_latency.load();
            
            double avg_latency = total_latency / frame_count;
            RCLCPP_INFO(node_->get_logger(), 
                       "Camera %s: FPS=%.1f, Latency: avg=%.2fms, min=%.2fms, max=%.2fms",
                       config_.display_name.c_str(), 
                       static_cast<double>(frame_count),
                       avg_latency, 
                       min_latency, 
                       max_latency);
            
            // 重置统计
            stats_.frame_count = 0;
            stats_.total_latency = 0;
            stats_.max_latency = 0;
            stats_.min_latency = std::numeric_limits<double>::max();
        }
    }
    
    bool isRunning() const {
        return is_running_;
    }
    
    std::string getDisplayName() const {
        return config_.display_name;
    }

private:
    bool initPipeline() {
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
            return false;
        }
        
        // 获取appsink元素
        GstElement *sink = gst_bin_get_by_name(GST_BIN(pipeline_), "appsink");
        
        // 设置appsink属性
        g_object_set(G_OBJECT(sink), 
                    "emit-signals", FALSE,  // 不使用信号，我们将手动拉取样本
                    "sync", FALSE, 
                    "max-buffers", global_settings_.max_buffers,
                    "drop", global_settings_.drop_frames,
                    NULL);
        
        return true;
    }
    
    std::string createPipelineString() {


        std::string timestamp = getCurrentTimestamp();
        std::string file_location = global_settings_.record_directory + "/" + 
                                  config_.display_name + "_" + timestamp + ".mkv";
        
                            
        std::string pipeline_str = config_.pipeline_str;

        // std::string pipeline_str = 
        // "v4l2src device=" + config_.device + " io-mode=2 ! "
        // "video/x-raw, format=UYVY, width=" + std::to_string(config_.width) + 
        // ", height=" + std::to_string(config_.height) + 
        // ", framerate=" + std::to_string(config_.fps) + "/1!"
        // "nvvidconv nvbuf-memory-type=nvbuf-mem-surface-array ! "
        // "video/x-raw(memory:NVMM), format=NV12 ! "
        // "tee name=t ! "
        // "queue ! nvv4l2h265enc bitrate=" + std::to_string(config_.bitrate) + " ! "
        // "h265parse ! "
        // "video/x-h265, stream-format=byte-stream ! "
        // "appsink name=appsink "
        // "t. ! queue ! nvvidconv nvbuf-memory-type=nvbuf-mem-surface-array interpolation-method=1 ! "
        // " video/x-raw(memory:NVMM), width=320, height=240, format=NV12  ! nv3dsink"

    //    std::string pipeline_str =
    //     "v4l2src device=" + config_.device + " io-mode=2 ! "
    //     "video/x-raw,format=UYVY,"
    //     "width="  + std::to_string(config_.width)  + ","
    //     "height=" + std::to_string(config_.height) + ","
    //     "framerate=" + std::to_string(config_.fps) + "/1 ! "
    //     "nvvidconv nvbuf-memory-type=nvbuf-mem-surface-array ! "
    //     "video/x-raw(memory:NVMM),format=NV12 ! "
    //     /* --------------  tee -------------- */
    //     "tee name=t ! "
    //     /* -------------- 分支1：H.265 录制 -------------- */
    //     "queue ! "
    //     "nvv4l2h265enc bitrate=" + std::to_string(config_.bitrate) + " ! "
    //     "h265parse ! "
    //     "video/x-h265,stream-format=byte-stream ! "
    //     "appsink name=appsink "
    //     /* -------------- 分支2：共享内存给 gscam -------------- */
    //     "t. ! queue ! "
    //     "video/x-raw(memory:NVMM),format=NV12 ! "
    //     // 在NVMM域内直接缩放
    //     "nvvidconv flip-method=0 ! "
    //     "video/x-raw(memory:NVMM),width=320,height=240,format=NV12 ! "
    //     "nvvidconv ! "  // 然后进行缩放
    //     "video/x-raw, format=BGRx ! "
    //     "nvvidconv ! video/x-raw,format=BGRx ! "  // 转换为gscam常用的格式
    //     "videoconvert ! video/x-raw,format=BGR ! " // 确保格式兼容性
    //     "shmsink socket-path=/tmp/gst_shm sync=false wait-for-connection=false shm-size=" + std::to_string(320 * 240 * 2 * 4)

        // "t. ! queue ! "
        // "nvvidconv ! "                          
        // "video/x-raw,format=NV12,width=320,height=240,framerate=30/1 ! "
        // "videoconvert ! "                       
        // "video/x-raw,format=RGB ! "
        // "shmsink socket-path=/tmp/video_socket shm-size=20000000 wait-for-connection=0"

        // "t. ! queue ! "
        // "nvvidconv ! "
        // "video/x-raw,format=RGB,width=320,height=240,framerate=" +
        //     std::to_string(config_.fps) + "/1 ! "
        // "videoconvert ! "                       // 确保格式对齐
        // "shmsink socket-path=/tmp/gst_shm "
        // "sync=false wait-for-connection=false";
        // "t. ! queue ! nvvidconv nvbuf-memory-type=nvbuf-mem-surface-array interpolation-method=1 ! "
        // " video/x-raw(memory:NVMM), width=320, height=240, format=NV12 ! nv3dsink"
        


        // std::string pipeline_str = 
        // "v4l2src device=" + config_.device + " ! "
        // "video/x-raw, format=UYVY, width=" + std::to_string(config_.width) + 
        // ", height=" + std::to_string(config_.height) + 
        // ", framerate=" + std::to_string(config_.fps) + "/1!"
        // "nvvidconv ! "
        // "video/x-raw(memory:NVMM), format=I420 ! "
        // "tee name=t ! "
        // "queue ! nvv4l2h265enc bitrate=" + std::to_string(config_.bitrate) + " ! "
        // "h265parse ! "
        // "video/x-h265, stream-format=byte-stream ! "
        // "appsink name=appsink "
        // "t. ! queue ! nvvidconv ! "
        // " video/x-raw, width=320, height=240, format=NV12 ! nvvidconv ! nvegltransform ! nveglglessink"

        // "t. ! queue ! nvvidconv compute-hw=GPU nvbuf-memory-type=nvbuf-mem-cuda-device interpolation-method=1 ! "
        // " video/x-raw, width=320, height=240, format=NV12  ! nv3dsink"
        



        // "t. ! queue ! nvvidconv ! "
        // " video/x-raw, width=320, height=240! nvvidconv ! nvegltransform ! nveglglessink"
        
        // "t. ! queue ! nvoverlaysink"
        // "t. ! queue ! "
        // "autovideosink"

        // "t. ! queue ! nvv4l2h265enc bitrate=" + std::to_string(config_.bitrate) + " ! "
        // "h265parse ! matroskamux ! filesink location=" + file_location
        ;

        // std::string pipeline_str = 
        //     "v4l2src device=" + config_.device + " ! "
        //     "video/x-raw, format=YUY2, width=" + std::to_string(config_.width) + 
        //     ", height=" + std::to_string(config_.height) + 
        //     ", framerate=" + std::to_string(config_.fps) + "/1 ! ";
        
        // // 添加旋转和翻转
        // if (config_.rotation != 0 || config_.flip_horizontal || config_.flip_vertical) {
        //     pipeline_str += "videoflip ";
        //     if (config_.rotation != 0) {
        //         pipeline_str += "video-direction=" + std::to_string(config_.rotation) + " ";
        //     }
        //     if (config_.flip_horizontal) {
        //         pipeline_str += "horizontal-flip=true ";
        //     }
        //     if (config_.flip_vertical) {
        //         pipeline_str += "vertical-flip=true ";
        //     }
        //     pipeline_str += "! ";
        // }
        
        // pipeline_str += "nvvidconv ! "
        //     "video/x-raw(memory:NVMM), format=I420 ! "
        //     "nvv4l2h265enc bitrate=" + std::to_string(config_.bitrate);
        
        // // 添加编码预设
        // if (global_settings_.encoding_preset == "low-latency") {
        //     pipeline_str += " preset-level=1";
        // } else if (global_settings_.encoding_preset == "ultra-low-latency") {
        //     pipeline_str += " preset-level=0";
        // }
        
        // // 添加GOP大小
        // if (global_settings_.gop_size > 0) {
        //     pipeline_str += " insert-sps-pps=1 insert-vui=1 iframeinterval=" + std::to_string(global_settings_.gop_size);
        // }
        
        // // 添加码率控制
        // if (global_settings_.rate_control == "vbr") {
        //     pipeline_str += " EnableTwopassCBR=0";
        // }
        
        // pipeline_str += " ! "
        //     "h265parse ! "
        //     "video/x-h265, stream-format=byte-stream ! ";
        
        // // 添加录制功能
        // if (global_settings_.record_to_file) {
        //     std::string timestamp = getCurrentTimestamp();
        //     std::string filename = global_settings_.record_directory + "/" + 
        //                           config_.display_name + "_" + timestamp + ".mkv";
            
        //     pipeline_str += "tee name=t ! "
        //         "queue ! appsink name=appsink "
        //         "t. ! queue ! matroskamux ! filesink location=" + filename;
        // } else {
        //     pipeline_str += "appsink name=appsink";
        // }

        std::cout << pipeline_str << std::endl;
        
        return pipeline_str;
    }
    
    void processingLoop() {
        // 获取appsink元素
        GstElement *sink = gst_bin_get_by_name(GST_BIN(pipeline_), "appsink");
        static int count1 = 0;
        static int count2 = 0;
        static int count3 = 0;
        static int count4 = 0;
        static int count5 = 0;
        static int count6 = 0;
        
        while (is_running_) {
            auto start_time = std::chrono::steady_clock::now();
            
            // 拉取样本
            GstSample *sample = gst_app_sink_pull_sample(GST_APP_SINK(sink));
            if (!sample) {
                // 样本拉取失败，可能是管道问题
                RCLCPP_ERROR(node_->get_logger(), "Failed to pull sample from camera: %s", config_.display_name.c_str());
                
                if (global_settings_.auto_restart) {
                    // 在单独的线程中重启摄像头，避免阻塞当前线程
                    std::thread([this]() {
                        this->restart();
                    }).detach();
                }
                
                break;
            }
            
            // 获取缓冲区
            GstBuffer *buffer = gst_sample_get_buffer(sample);
            if (!buffer) {
                gst_sample_unref(sample);
                continue;
            }
            
            // 映射缓冲区
            GstMapInfo map;
            if (gst_buffer_map(buffer, &map, GST_MAP_READ)) {
                // 创建ROS2图像消息

                auto msg = std::make_shared<sensor_msgs::msg::Image>();
                msg->header.stamp = node_->now();
                msg->header.frame_id = "camera_" + config_.device;
                msg->height = 1;  // 编码数据不是图像，所以高度设为1
                msg->width = map.size;  // 数据大小作为宽度
                msg->encoding = "h265";
                msg->is_bigendian = false;
                msg->step = map.size;  // 一行数据的大小
                msg->data.resize(map.size);
                
                // 复制数据
                std::memcpy(msg->data.data(), map.data, map.size);
                // std::cout << map.size << std::endl;
                
                // 发布消息
                publisher_->publish(*msg);
                // std::cout << "published: " << ++count1 << std::endl;
                if (config_.device == "/dev/video4")
                {
                    std::cout << "published video 1: " << ++count2 << std::endl;
                }

                if (config_.device == "/dev/video0")
                {
                    std::cout << "published video 0: " << ++count1 << std::endl;
                }

                if (config_.device == "/dev/video2")
                {
                    std::cout << "published video 2: " << ++count3 << std::endl;
                }

                if (config_.device == "/dev/video3")
                {
                    std::cout << "published video 3: " << ++count4 << std::endl;
                }

                if (config_.device == "/dev/video6")
                {
                    std::cout << "published video 6: " << ++count5 << std::endl;
                }

                if (config_.device == "/dev/video7")
                {
                    std::cout << "published video 7: " << ++count6 << std::endl;
                }

                
                // 取消映射
                gst_buffer_unmap(buffer, &map);
            }
            
            gst_sample_unref(sample);
            
            // 计算处理延迟
            auto end_time = std::chrono::steady_clock::now();
            double latency = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();
            // std::cout << "latency: " << latency << std::endl;
            
            // 更新性能统计
            // updatePerformanceStats(latency);
        }
        
        gst_object_unref(sink);
    }
    
    std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        
        std::stringstream ss;
        ss << std::put_time(std::localtime(&in_time_t), "%Y%m%d_%H%M%S");
        return ss.str();
    }
    
    rclcpp::Node* node_;
    CameraConfig config_;
    GlobalSettings global_settings_;
    rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr publisher_;
    GstElement *pipeline_;
    std::thread processing_thread_;
    std::atomic<bool> is_running_;
    PerformanceStats stats_;
    int restart_attempts_;
};

class MultiThreadCameraPublisher : public rclcpp::Node
{
public:
    MultiThreadCameraPublisher() : Node("multi_thread_camera_publisher"), config_parser_(this)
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
        
        // 设置主题重映射参数
        auto topic_remapping = config_parser_.getTopicRemapping();
        this->declare_parameters("", topic_remapping);
        
        // 初始化GStreamer
        gst_init(NULL, NULL);
        
        // 获取配置
        auto camera_configs = config_parser_.getCameraConfigs();
        auto global_settings = config_parser_.getGlobalSettings();
        
        // 创建摄像头处理器
        for (const auto& config : camera_configs) {
            auto processor = std::make_shared<CameraProcessor>(this, config, global_settings);
            cameras_.push_back(processor);
        }
        
        // 启动所有摄像头
        for (auto& camera : cameras_) {
            if (!camera->start()) {
                RCLCPP_ERROR(this->get_logger(), "Failed to start camera: %s", camera->getDisplayName().c_str());
            }
        }
        
        // 启动性能监控定时器
        // if (global_settings.enable_performance_monitoring) {
        //     performance_timer_ = this->create_wall_timer(
        //         std::chrono::duration<double>(global_settings.performance_log_interval),
        //         std::bind(&MultiThreadCameraPublisher::logPerformanceStats, this));
        // }
        
        // 启动健康检查定时器
        // health_check_timer_ = this->create_wall_timer(
        //     std::chrono::seconds(5),
        //     std::bind(&MultiThreadCameraPublisher::healthCheck, this));
        
        // RCLCPP_INFO(this->get_logger(), "Multi-thread camera publisher started with %zu cameras", cameras_.size());
    }
    
    ~MultiThreadCameraPublisher() override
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
    
    void healthCheck() {
        for (auto& camera : cameras_) {
            if (!camera->isRunning()) {
                RCLCPP_WARN(this->get_logger(), "Camera %s is not running", camera->getDisplayName().c_str());
                
                // 尝试重启
                auto global_settings = config_parser_.getGlobalSettings();
                if (global_settings.auto_restart) {
                    std::thread([camera]() {
                        camera->restart();
                    }).detach();
                }
            }
        }
    }
    
    ConfigParser config_parser_;
    std::vector<std::shared_ptr<CameraProcessor>> cameras_;
    rclcpp::TimerBase::SharedPtr performance_timer_;
    rclcpp::TimerBase::SharedPtr health_check_timer_;
};

int main(int argc, char * argv[])
{
    rclcpp::init(argc, argv);
    auto node = std::make_shared<MultiThreadCameraPublisher>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}