// server.cpp
#include "package.h"
#include <iostream>
#include <thread>
#include <mutex>
#include <atomic>
#include <vector>
#include <map>
#include <chrono>
#include <fstream>
#include <cctype>
#include <cmath>
#include <unordered_map>
#include <sstream>

struct Range {
    bool is_int = true;
    double min_val = 0.0;
    double max_val = 0.0;
    
    Range() = default;
    Range(double minv, double maxv, bool integer = true) 
        : is_int(integer), min_val(minv), max_val(maxv) {}
};

class Server {

private:
    int sock_file_desc;
    struct sockaddr_in server_addr;
    std::unordered_map<std::string, Range> limits;
    std::atomic<int> active_clients{0};
    std::mutex mutex_;
    NetworkConfig config;
    bool running = true;
    
    void log(const std::string& msg) {
        if (config.verbose) {
            std::lock_guard<std::mutex> lock(mutex_);
            auto now = std::chrono::system_clock::now();
            auto time_t = std::chrono::system_clock::to_time_t(now);
            std::string time_str = std::ctime(&time_t);
            time_str.pop_back();
            Color::setColor(Color::BLUE);
            std::cout << "[" << time_str << "] " << msg << std::endl;
            Color::setColor(Color::RESET);
        }
    }
    
    std::string trim(const std::string& str) {
        size_t start = str.find_first_not_of(" \t\n\r");
        if (start == std::string::npos) return "";
        size_t end = str.find_last_not_of(" \t\n\r");
        return str.substr(start, end - start + 1);
    }
    
    double parseNumber(const std::string& str) {
        return std::stod(trim(str));
    }
    
    bool parseLimitsJSON(const std::string& json_text) {
        size_t limits_pos = json_text.find("\"limits\"");
        if (limits_pos == std::string::npos) {
            std::cerr << "[ERROR] 'limits' not found" << std::endl;
            return false;
        }
        
        size_t array_start = json_text.find('[', limits_pos);
        if (array_start == std::string::npos) {
            std::cerr << "[ERROR] Array start not found" << std::endl;
            return false;
        }
        
        size_t pos = array_start;
        while (true) {
            size_t obj_start = json_text.find('{', pos);
            if (obj_start == std::string::npos) break;
            size_t obj_end = json_text.find('}', obj_start);
            if (obj_end == std::string::npos) break;
            
            std::string obj = json_text.substr(obj_start + 1, obj_end - obj_start - 1);
            
            size_t param_pos = 0;
            while (true) {
                size_t name_start = obj.find('"', param_pos);
                if (name_start == std::string::npos) break;
                size_t name_end = obj.find('"', name_start + 1);
                if (name_end == std::string::npos) break;
                std::string param_name = obj.substr(name_start + 1, name_end - name_start - 1);
                
                size_t colon_pos = obj.find(':', name_end);
                if (colon_pos == std::string::npos) break;
                
                size_t bracket_start = obj.find('[', colon_pos);
                if (bracket_start == std::string::npos) break;
                size_t bracket_end = obj.find(']', bracket_start);
                if (bracket_end == std::string::npos) break;
                
                std::string range_str = obj.substr(bracket_start + 1, bracket_end - bracket_start - 1);
                
                size_t comma_pos = range_str.find(',');
                if (comma_pos == std::string::npos) break;
                
                std::string min_str = range_str.substr(0, comma_pos);
                std::string max_str = range_str.substr(comma_pos + 1);
                
                double min_val = parseNumber(min_str);
                double max_val = parseNumber(max_str);
                
                bool is_int = (min_val == std::floor(min_val) && max_val == std::floor(max_val));
                
                limits[param_name] = Range(min_val, max_val, is_int);
                
                std::cout << "[LOAD] " << param_name << " = [" << min_val << ", " << max_val << "]" << std::endl;
                
                param_pos = bracket_end + 1;
            }
            
            pos = obj_end + 1;
        }
        
        return !limits.empty();
    }
    
    double decodeValue(const std::string& param_name, uint8_t encoded) {
        if (param_name == "X") {
            // X: 6 бит [0, 63]
            return static_cast<double>(encoded & 0x3F); 
        }
        else if (param_name == "Y") {
            // Y: 6 бит [-32, 31]
            return static_cast<double>(static_cast<int>(encoded & 0x3F) - 32);
        }
        else if (param_name == "V") {
            // V: 8 бит [0, 255]
            return static_cast<double>(encoded);
        }
        else if (param_name == "M") {
            // M: 2 бита [0, 3]
            return static_cast<double>(encoded & 0x03);
        }
        else if (param_name == "S") {
            // S: 2 бита [0, 3]
            return static_cast<double>(encoded & 0x03);
        }
        else if (param_name == "A") {
            // A:  [-12.7, 12.8]
            double t = encoded / 255.0;
            auto it = limits.find("A");
            if (it != limits.end()) {
                double range = it->second.max_val - it->second.min_val;
                return it->second.min_val + t * range;
            }

            const double MIN_A = -12.7;
            const double MAX_A = 12.8;
            return MIN_A + t * (MAX_A - MIN_A);
        }
        else if (param_name == "P") {
        // P: 8 бит [0, 130]
            if (encoded > 130) {
                return static_cast<double>(encoded);  
            }
            return static_cast<double>(encoded);
        }
        
        return static_cast<double>(encoded);
    }
    
    bool checkParameter(const std::string& name, uint8_t encoded_value) {
        
        auto it = limits.find(name);
        if (it == limits.end()) {
            return false;
        }
        
        const Range& range = it->second;
        double actual_value = decodeValue(name, encoded_value);
        const double EPSILON = 1e-6;
        
        if (actual_value < range.min_val - EPSILON || actual_value > range.max_val + EPSILON) {
            return false;
        }
        return true;
    }
    
    void handleClient(struct sockaddr_in client_addr, DataPackage packet) {
        active_clients++;
        
        std::string client_ip = inet_ntoa(client_addr.sin_addr); // получение ip и порта клиента
        int client_port = ntohs(client_addr.sin_port);
        
        log("Client IP:: " + client_ip + " port: " + std::to_string(client_port));
        log(" RAW Packet: " + packet.toString());
        
        std::ostringstream decoded;
        decoded << "  Decoded: X=" << decodeValue("X", packet.getX())
                << " Y=" << decodeValue("Y", packet.getY())
                << " V=" << decodeValue("V", packet.getV())
                << " M=" << decodeValue("M", packet.getM())
                << " S=" << decodeValue("S", packet.getS())
                << " A=" << decodeValue("A", packet.getA())
                << " P=" << decodeValue("P", packet.getP());
        log(decoded.str());
        
        // Формируем ответ
        ServerResponse response;
        response.is_valid = true;
        
        if (!checkParameter("X", packet.getX()) ||!checkParameter("Y", packet.getY()) ||
            !checkParameter("V", packet.getV()) ||!checkParameter("M", packet.getM()) ||
            !checkParameter("S", packet.getS()) ||!checkParameter("A", packet.getA()) ||
            !checkParameter("P", packet.getP())) {
            response.is_valid = false;
        }
        
        response.send(sock_file_desc, client_addr);
        Color::setColor(Color::MAGENTA);
        log("  Server response --> " + response.toString());
        Color::setColor(Color::RESET);
        active_clients--;
    }
    
public:
    Server(const NetworkConfig& cfg) : config(cfg) {
        sock_file_desc = socket(AF_INET, SOCK_DGRAM, 0);
        if (sock_file_desc < 0) {
            perror("socket");
            exit(1);
        }
        
        int opt = 1;
        if (setsockopt(sock_file_desc, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) { // настройка переиспользования адреса
            perror("setsockopt");
            exit(1);
        }
        
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_addr.s_addr = INADDR_ANY;
        server_addr.sin_port = htons(config.port);
        
        if (bind(sock_file_desc, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
            perror("bind");
            exit(1);
        }
        Color::setColor(Color::YELLOW);
        log("[SERVER START] listening on UDP port > " + std::to_string(config.port));
        Color::setColor(Color::RESET);
    }
    
    bool loadLimits(const std::string& filename) {
        std::ifstream f(filename);
        if (!f.is_open()) {
            Color::setColor(Color::RED);
            std::cerr << "[ERROR] Cannot open " << filename << std::endl;
            Color::setColor(Color::RESET);
            return false;
        }
        
        std::stringstream buffer;
        buffer << f.rdbuf();
        std::string json_text = buffer.str();
        
        if (!parseLimitsJSON(json_text)) {
            return false;
        }
                
        std::vector<std::string> params = {"X", "Y", "V", "M", "S", "A", "P"}; // обязательные параметры
        for (const auto& t : params) {
            if (limits.find(t) == limits.end()) {
                Color::setColor(Color::RED);
                std::cerr << "[SERVER] Missing parameter: " << t << std::endl;
                Color::setColor(Color::RESET);
            }
        }
        
        return !limits.empty();
    }
    
    void run() {
        Color::setColor(Color::GREEN);
        log("[SERVER] The server has successfully started and is ready to accept clients ---->");
        Color::setColor(Color::RESET);
        while (running) {
            DataPackage packet;
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);
            
            if (!packet.receive(sock_file_desc, client_addr, addr_len, config.timeout_seconds)) {
                continue;
            }
            
            if (active_clients >= config.max_clients) {
                Color::setColor(Color::CYAN);
                log("Maximum clients reached, rejecting connection");
                Color::setColor(Color::RESET);
                ServerResponse response;
                response.is_valid = false;
                continue;
            }
            
            // создаём отдельный поток для клиента
            std::thread client_thread(&Server::handleClient, this, client_addr, packet);
            client_thread.detach();
        }
    }
    
    void stop() {
        running = false;
        close(sock_file_desc);
    }
    
    ~Server() {
        stop();
    }
};

int main(int argc, char* argv[]) {
    NetworkConfig config = NetworkConfig::confFromArgs(argc, argv);
    
    Server server(config);
    
    if (!server.loadLimits("limits.json")) {
        return 1;
    }
    
    server.run();
    
    return 0;
}