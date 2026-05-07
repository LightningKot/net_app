#include "package.h"
#include <iostream>
#include <string>
#include <cmath>

class Client {

private:
    int sock_file_desc;
    struct sockaddr_in server_addr;
    NetworkConfig config;
    

    bool encToPacket(const std::string& param_name, double real_value, uint8_t& encoded) {
    
        if (param_name == "X") { // X: 6 бит [0, 63]
            if (real_value < 0 || real_value > 63) return false;
                encoded = static_cast<uint8_t>(real_value);
        }
        else if (param_name == "Y") { // Y: 6 бит [-32, 31] 
            if (real_value < -32 || real_value > 31) return false;
                encoded = static_cast<uint8_t>(real_value + 32); 
        }
        else if (param_name == "V") { // V: 8 бит [0, 255]
            if (real_value < 0 || real_value > 255) return false;
            encoded = static_cast<uint8_t>(real_value); 
        }
        else if (param_name == "M") { // M: 2 бита [0, 3]
            if (real_value < 0 || real_value > 3) return false;
            encoded = static_cast<uint8_t>(real_value);
        }
        else if (param_name == "S") { // S: 2 бита [0, 3]
            if (real_value < 0 || real_value > 3) return false;
            encoded = static_cast<uint8_t>(real_value);
        }
        else if (param_name == "A") { // A: 8 бит [-12.7, 12.8]
            const double MIN_A = -12.7;
            const double MAX_A = 12.8;
            if (real_value < MIN_A || real_value > MAX_A) return false;
            // Нормализация 0-255
            double t = (real_value - MIN_A) / (MAX_A - MIN_A);
            encoded = static_cast<uint8_t>(t * 255.0);
        }
        else if (param_name == "P") { // P: 8 бит [0, 130]
            if (real_value < 0 || real_value > 130) return false;
            encoded = static_cast<uint8_t>(real_value);
        }
        else {
            return false;
        }
        return true;
    }

    
    bool inputParamsPack(DataPackage& packet) {
        Color::setColor(Color::CYAN);
        std::cout << "\nEnter parameters -->" << std::endl;
        std::cout << "Input: X Y V M S A P" << std::endl;
        std::cout << "Example: 30 0 200 2 1 0.5 100" << std::endl;
        std::cout << "$ ";
        Color::setColor(Color::RESET);
        
        double x, y, v, m, s, a, p;
        std::cin >> x >> y >> v >> m >> s >> a >> p;
        
        uint8_t enc_x, enc_y, enc_v, enc_m, enc_s, enc_a, enc_p;
        
        if (!encToPacket("X", x, enc_x)) {
            Color::setColor(Color::RED);
            std::cerr << "Invalid X" << std::endl;
            return false;
        }
        if (!encToPacket("Y", y, enc_y)) {
            Color::setColor(Color::RED);
            std::cerr << "Invalid Y" << std::endl;
            return false;
        }
        if (!encToPacket("V", v, enc_v)) {
            Color::setColor(Color::RED);
            std::cerr << "Invalid V" << std::endl;
            return false;
        }
        if (!encToPacket("M", m, enc_m)) {
            Color::setColor(Color::RED);
            std::cerr << "Invalid M" << std::endl;
            return false;
        }
        if (!encToPacket("S", s, enc_s)) {
            Color::setColor(Color::RED);
            std::cerr << "Invalid S" << std::endl;
            return false;
        }
        if (!encToPacket("A", a, enc_a)) {
            Color::setColor(Color::RED);
            std::cerr << "Invalid A" << std::endl;
            return false;
        }
        if (!encToPacket("P", p, enc_p)) {
            Color::setColor(Color::RED);
            std::cerr << "Invalid P" << std::endl;
            return false;
        }
        
        packet.setX(enc_x);
        packet.setY(enc_y);
        packet.setV(enc_v);
        packet.setM(enc_m);
        packet.setS(enc_s);
        packet.setA(enc_a);
        packet.setP(enc_p);
        
        if (config.verbose) {
            std::cout << "\n[ENCODED] data:: " << packet.toString() << std::endl;
        }
        
        return true;
    }
    
public:

    Client(const NetworkConfig& cfg) : config(cfg) {
        
        sock_file_desc = socket(AF_INET, SOCK_DGRAM, 0);
        if (sock_file_desc < 0) {
            perror("socket");
            exit(1);
        }
        
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(config.port);
        
        if (inet_pton(AF_INET, config.server_ip.c_str(), &server_addr.sin_addr) <= 0) {
            perror("inet_pton");
            exit(1);
        }
        
        if (config.verbose) {
            Color::setColor(Color::YELLOW);
            std::cout << "Client configured:" << std::endl;
            std::cout << "  Server: " << config.server_ip << ":" << config.port << std::endl;
            std::cout << "  Timeout: " << config.timeout_seconds << " seconds" << std::endl;
            Color::setColor(Color::RESET);
        }
    }
    
    void sendAndReceive() {
        DataPackage packet;
        
        if (!inputParamsPack(packet)) {
            return;
        }
        if (!packet.send(sock_file_desc, server_addr)) {
            Color::setColor(Color::RED);
            std::cerr << "Failed to send packet" << std::endl;
            return;
        }
        
        if (config.verbose) {
            Color::setColor(Color::CYAN);
            std::cout << "[SENT] Packet sent to " << config.server_ip << ":" << config.port << std::endl;
            Color::setColor(Color::RESET);
        }
        
        ServerResponse response;
        socklen_t len = sizeof(server_addr);
        
        if (!response.receive(sock_file_desc, server_addr, len, config.timeout_seconds)) {
            Color::setColor(Color::RED);
            std::cerr << "No response from server (timeout after " 
                      << config.timeout_seconds << " seconds)" << std::endl;
            return;
        }
        
        std::cout << "\n[SERVER RESPONSE] ";
        if (response.is_valid) {
            Color::setColor(Color::GREEN);
            std::cout << "[+] VALID: ";
            Color::setColor(Color::RESET);
        } else {
            Color::setColor(Color::RED);
            std::cout << "[-] INVALID: ";
            Color::setColor(Color::RESET);
        }
        std::cout << response.message << std::endl;
        
        // Дополнительная информация о формате ответа
        if (config.verbose) {
            std::cout << "  [Debug] Response format: byte-0=0 (server), byte-1=" 
                      << (response.is_valid ? "1" : "0") << " (valid flag)" << std::endl;
        }
    }
    
    ~Client() { close(sock_file_desc); }
};

int main(int argc, char* argv[]) {

    NetworkConfig config = NetworkConfig::confFromArgs(argc, argv);
    
    Client client(config);
    client.sendAndReceive();
    
    return 0;
}