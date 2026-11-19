// Host-side receiver for macOS/Linux. No third-party dependencies.
// Build: c++ -std=c++17 -Wall -Wextra save_picture.cpp -o save_picture
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <glob.h>
#include <iomanip>
#include <iostream>
#include <poll.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

using Bytes = std::vector<unsigned char>;

static std::runtime_error system_error(const std::string& action) {
    return std::runtime_error(action + ": " + std::strerror(errno));
}

static std::string find_port() {
    std::vector<std::string> ports;
    for (const char* pattern : {"/dev/cu.usbmodem*", "/dev/ttyACM*"}) {
        glob_t matches{};
        int result = glob(pattern, 0, nullptr, &matches);
        if (result == 0) {
            for (size_t i = 0; i < matches.gl_pathc; ++i)
                ports.emplace_back(matches.gl_pathv[i]);
        }
        globfree(&matches);
    }
    if (ports.size() != 1)
        throw std::runtime_error("Specify --port /dev/cu.usbmodem... (no unique serial device found)");
    return ports.front();
}

class SerialPort {
    int fd_ = -1;
    termios original_{};
public:
    SerialPort(const std::string& path, speed_t baud) {
        fd_ = open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd_ < 0) throw system_error("Open " + path);
        if (tcgetattr(fd_, &original_) < 0) {
            auto error = system_error("Read serial settings");
            close(fd_);
            throw error;
        }
        termios settings = original_;
        cfmakeraw(&settings);
        settings.c_cflag |= CLOCAL | CREAD;
#ifdef CRTSCTS
        settings.c_cflag &= ~CRTSCTS;
#endif
        settings.c_cc[VMIN] = 0;
        settings.c_cc[VTIME] = 0;
        if (cfsetispeed(&settings, baud) < 0 || cfsetospeed(&settings, baud) < 0 ||
            tcsetattr(fd_, TCSANOW, &settings) < 0) {
            auto error = system_error("Configure serial port");
            close(fd_);
            throw error;
        }
    }
    ~SerialPort() { tcsetattr(fd_, TCSANOW, &original_); close(fd_); }
    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;
    int fd() const { return fd_; }
};

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    throw std::runtime_error("Invalid image data on serial connection");
}

static Bytes receive_picture(int fd, int timeout) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout);
    bool started = false;
    Bytes picture;
    std::string pending;
    while (std::chrono::steady_clock::now() < deadline) {
        pollfd event{fd, POLLIN, 0};
        int ready = poll(&event, 1, 100);
        if (ready < 0) {
            if (errno == EINTR) continue;
            throw system_error("Wait for serial data");
        }
        if (ready == 0) continue;
        char buffer[512];
        ssize_t count = read(fd, buffer, sizeof(buffer));
        if (count < 0) {
            if (errno == EAGAIN || errno == EINTR) continue;
            throw system_error("Read serial data");
        }
        if (count == 0) throw std::runtime_error("Serial connection closed before capture completed");
        pending.append(buffer, static_cast<size_t>(count));
        size_t newline;
        while ((newline = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, newline);
            pending.erase(0, newline + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("ARDUCAM_ERROR", 0) == 0) throw std::runtime_error(line);
            if (!started) {
                if (line == "ARDUCAM_BEGIN") started = true;
                else std::cout << line << '\n';
                continue;
            }
            if (line.rfind("ARDUCAM_END ", 0) == 0) {
                const std::string size = line.substr(12);
                if (size.empty() || size.find_first_not_of("0123456789") != std::string::npos)
                    throw std::runtime_error("Invalid capture byte count");
                auto expected = std::stoull(size);
                if (picture.size() != expected)
                    throw std::runtime_error("Expected " + size + " bytes, received " + std::to_string(picture.size()));
                return picture;
            }
            if (line.empty() || line.size() % 2)
                throw std::runtime_error("Invalid image data on serial connection");
            for (size_t i = 0; i < line.size(); i += 2)
                picture.push_back(static_cast<unsigned char>((hex_digit(line[i]) << 4) | hex_digit(line[i + 1])));
            if (picture.size() > 16 * 1024 * 1024)
                throw std::runtime_error("Capture exceeds camera FIFO size");
        }
        if (pending.size() > 4096) throw std::runtime_error("Serial line too long");
    }
    throw std::runtime_error("No complete capture received; reset the board and try again");
}

static std::filesystem::path save_temp(const Bytes& data, const std::string& prefix,
                                      const std::string& suffix) {
    std::string pattern = (std::filesystem::temp_directory_path() / (prefix + "XXXXXX" + suffix)).string();
    std::vector<char> name(pattern.begin(), pattern.end());
    name.push_back('\0');
    int fd = mkstemps(name.data(), static_cast<int>(suffix.size()));
    if (fd < 0) throw system_error("Create temporary file");
    size_t offset = 0;
    while (offset < data.size()) {
        ssize_t count = write(fd, data.data() + offset, data.size() - offset);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) {
            auto error = system_error("Write temporary file");
            close(fd);
            unlink(name.data());
            throw error;
        }
        offset += static_cast<size_t>(count);
    }
    if (close(fd) < 0) throw system_error("Close temporary file");
    return name.data();
}

static std::string hex_bytes(const Bytes& data, size_t begin, size_t end) {
    std::ostringstream output;
    for (size_t i = begin; i < end; ++i)
        output << (i == begin ? "" : " ") << std::hex << std::setfill('0')
               << std::setw(2) << static_cast<unsigned>(data[i]);
    return output.str();
}

static void save_picture(const Bytes& picture) {
    const Bytes start_marker{0xff, 0xd8}, end_marker{0xff, 0xd9};
    auto start = std::search(picture.begin(), picture.end(), start_marker.begin(), start_marker.end());
    auto end = start == picture.end() ? picture.end() :
        std::search(start + 2, picture.end(), end_marker.begin(), end_marker.end());
    if (end == picture.end()) {
        auto raw = save_temp(picture, "arducam_raw_", ".bin");
        throw std::runtime_error("Capture has no complete JPEG (" + std::to_string(picture.size()) +
            " bytes). First 16: " + hex_bytes(picture, 0, std::min<size_t>(16, picture.size())) +
            "; last 16: " + hex_bytes(picture, picture.size() > 16 ? picture.size() - 16 : 0, picture.size()) +
            ". Raw bytes saved to " + raw.string());
    }
    Bytes jpeg(start, end + 2);
    auto path = save_temp(jpeg, "arducam_", ".jpg");
    std::cout << "Saved " << jpeg.size() << " JPEG bytes to " << path.string() << '\n';
    if (start != picture.begin() || end + 2 != picture.end()) {
        auto raw = save_temp(picture, "arducam_raw_", ".bin");
        std::cout << "Skipped " << start - picture.begin() << " leading and "
                  << picture.end() - end - 2 << " trailing bytes; full transfer saved to "
                  << raw.string() << '\n';
    }
}

int main(int argc, char** argv) {
    try {
        std::string port;
        int timeout = 120;
        speed_t baud = B38400;
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--help" || arg == "-h") {
                std::cout << "Usage: ./save_picture [--port DEVICE] [--baud 38400] [--timeout 120]\n";
                return 0;
            }
            if (i + 1 >= argc) throw std::runtime_error("Missing value for " + arg);
            std::string value = argv[++i];
            if (arg == "--port") port = value;
            else if (arg == "--timeout") {
                if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
                    throw std::runtime_error("Timeout must be a positive number of seconds");
                timeout = std::stoi(value);
                if (timeout <= 0) throw std::runtime_error("Timeout must be positive");
            } else if (arg == "--baud") {
                if (value == "9600") baud = B9600;
                else if (value == "19200") baud = B19200;
                else if (value == "38400") baud = B38400;
                else if (value == "57600") baud = B57600;
                else if (value == "115200") baud = B115200;
                else throw std::runtime_error("Unsupported baud rate");
            } else throw std::runtime_error("Unknown option: " + arg);
        }
        if (port.empty()) port = find_port();
        SerialPort connection(port, baud);
        std::cout << "Listening on " << port << ". Press the micro:bit reset button to capture." << std::endl;
        save_picture(receive_picture(connection.fd(), timeout));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Capture failed: " << error.what() << '\n';
        return 1;
    }
}
