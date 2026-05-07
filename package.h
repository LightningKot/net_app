#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <iostream>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/in.h>

#include "colorconsole.h"

struct NetworkConfig {
    
    std::string server_ip = "127.0.0.1";
    int port = 9000;
    int timeout_seconds = 3;
    int max_clients = 10;
    bool verbose = true;
    
    static NetworkConfig confFromArgs(int argc, char* argv[]) {
        NetworkConfig config;
        
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
            
            if (arg == "--ip" && i + 1 < argc) {
                config.server_ip = argv[++i];
            }
            else if (arg == "--port" && i + 1 < argc) {
                config.port = std::stoi(argv[++i]);
            }
            else if (arg == "--time" && i + 1 < argc) {
                config.timeout_seconds = std::stoi(argv[++i]);
            }
            else if (arg == "--max-connect" && i + 1 < argc) {
                config.max_clients = std::stoi(argv[++i]);
            }
            else if (arg == "--dbg") {
                config.verbose = false;
            }
            else if (arg == "-h" || arg == "--help") {
                printHelp(argv[0]);
                exit(0);
            }
        }
        
        return config;
    }
    
    static void printHelp(const char* program_name) {
        std::cout << "Usage: " << program_name << " [options]\n"
                  << "Options:\n"
                  << "  --ip <address>    //Server IP address (default: 127.0.0.1)\n"
                  << "  --port <port>     //Port (default: 9000)\n"
                  << "  --time <seconds>  //Timeout in seconds (default: 3)\n"
                  << "  --max-connect <num>   //Max clients (default: 10)\n"
                  << "  --dbg               //Disable debug\n"
                  << "  -h, --help          //Show help\n";
    }
};



struct PacketData {
    uint8_t x;
    uint8_t y;
    uint8_t v;
    uint8_t m;
    uint8_t s;
    uint8_t a;
    uint8_t p;
    uint16_t r;
};

class DataPackage {

private:
    PacketData data{};
    
    void encPackToWords(uint16_t words[4]) const {
        words[0] = (data.x & 0x3F) | ((data.y & 0x3F) << 6);
        words[1] = (data.v & 0xFF) |((data.m & 0x03) << 8) | ((data.s & 0x03) << 12);
        words[2] = (data.a & 0xFF) | ((data.p & 0xFF) << 8);
        words[3] = data.r;
    }
    
    void decPacketFromWords(const uint16_t words[4]) {
        data.x = words[0] & 0x3F;
        data.y = (words[0] >> 6) & 0x3F;
        data.v = words[1] & 0xFF;
        data.m = (words[1] >> 8) & 0x03;
        data.s = (words[1] >> 12) & 0x03;
        data.a = words[2] & 0xFF;
        data.p = (words[2] >> 8) & 0xFF;
        data.r = words[3];
    }
    
public:

    DataPackage() = default;
    
    void setX(uint8_t x) { data.x = x & 0x3F; }
    void setY(uint8_t y) { data.y = y & 0x3F; }
    void setV(uint8_t v) { data.v = v; }
    void setM(uint8_t m) { data.m = m & 0x03; }
    void setS(uint8_t s) { data.s = s & 0x03; }
    void setA(uint8_t a) { data.a = a; }
    void setP(uint8_t p) { data.p = p; }
    void setR(uint16_t r) { data.r = r; }
    
    uint8_t getX() const { return data.x; }
    uint8_t getY() const { return data.y; }
    uint8_t getV() const { return data.v; }
    uint8_t getM() const { return data.m; }
    uint8_t getS() const { return data.s; }
    uint8_t getA() const { return data.a; }
    uint8_t getP() const { return data.p; }
    uint16_t getR() const { return data.r; }
    
    void prepack(uint8_t buffer[8]) const {
        uint16_t words[4];
        encPackToWords(words);
        
        for (int i = 0; i < 4; i++) {
            uint16_t net_word = htons(words[i]);
            buffer[i * 2] = (net_word >> 8) & 0xFF;
            buffer[i * 2 + 1] = net_word & 0xFF;
        }
    }
    
    void openpack(const uint8_t buffer[8]) {
        uint16_t words[4];
        for (int i = 0; i < 4; i++) {
            uint16_t net_word = (buffer[i * 2] << 8) | buffer[i * 2 + 1];
            words[i] = ntohs(net_word); // Преобразование из сетевого порядка в порядок хоста
        }
        decPacketFromWords(words);
    }
    
    bool send(int sock_file_desc, const struct sockaddr_in& addr) const {
        uint8_t buffer[8];
        prepack(buffer);
        
        int n = sendto(sock_file_desc, buffer, 8, 0,
                      (const struct sockaddr*)&addr, sizeof(addr));
        return n == 8;
    }
    
    bool receive(int sock_file_desc, struct sockaddr_in& addr, socklen_t& addr_len, int timeout_sec = 3) {
        if (timeout_sec > 0) {
            struct timeval tv = {timeout_sec, 0};
            setsockopt(sock_file_desc, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)); //утсановка таймаута
        }
        
        uint8_t buffer[8]; // для пакета принятых данных
        int reclen = recvfrom(sock_file_desc, buffer, 8, 0, (struct sockaddr*)&addr, &addr_len); //прием пакета
        
        if (reclen != 8) {
            return false;
        }
        
        openpack(buffer);
        return true;
    }
    
    
    std::string toString() const {
        char buf[256];
        snprintf(buf, sizeof(buf),
                "X=%u Y=%u V=%u M=%u S=%u A=%u P=%u" "R=%u",
                data.x, data.y, data.v, data.m, data.s, data.a, data.p, data.r);
        return std::string(buf);
    }
};


struct ServerResponse {
    static constexpr uint8_t MSG_ID_RESPONSE = 0;
    static constexpr uint8_t FLAG_INVALID = 0;
    static constexpr uint8_t FLAG_VALID = 1;
    
    bool is_valid = false;
    std::string message = "";
    

    void prepack(uint8_t buffer[2]) const {
        buffer[0] = MSG_ID_RESPONSE;
        buffer[1] = is_valid ? FLAG_VALID : FLAG_INVALID;        
   }
    
    void openpack(const uint8_t buffer[2]) {

        if (buffer[0] != MSG_ID_RESPONSE) {
            is_valid = false;
            message = "[ServerResponse] Invalid message ID";
            return;
        }
        
        is_valid = (buffer[1] == FLAG_VALID);
    }
    
    bool send(int sock_file_desc, const struct sockaddr_in& addr) const {
        uint8_t buffer[2];
        prepack(buffer);
        
        size_t total_len = 2 + 1;  // ID + флаг + null
        
        int n = sendto(sock_file_desc, buffer, total_len, 0,
                      (const struct sockaddr*)&addr, sizeof(addr));
        
        return n == static_cast<int>(total_len);
    }
    
    bool receive(int sock_file_desc, struct sockaddr_in& addr, socklen_t& addr_len, int timeout_sec = 3) {
        if (timeout_sec > 0) {
            struct timeval tv = {timeout_sec, 0};
            setsockopt(sock_file_desc, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        }
        
        uint8_t buffer[2];
        int n = recvfrom(sock_file_desc, buffer, sizeof(buffer), 0,
                        (struct sockaddr*)&addr, &addr_len);
        
        if (n < 2) {
            message = "Response too short";
            return false;
        }
        
        openpack(buffer);
        return true;
    }
    
    std::string toString() const {
        if (is_valid) {
            return "[+] VALID: " + message;
        } else {
            return "[-] INVALID: " + message;
        }
    }
    
    std::string getStatusString() const {
        return is_valid ? "VALID" : "INVALID";
    }
};


