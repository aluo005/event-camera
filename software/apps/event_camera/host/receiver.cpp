// Build: c++ -std=c++17 -Wall -Wextra host/receiver.cpp -o receiver
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

using namespace std;

// Open the board at 38400 baud and preserve every binary byte on the connection.
int open_serial(const char* port) {
    int fd = open(port, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd == -1)
        throw runtime_error(string("Cannot open serial port: ") + strerror(errno));
    termios settings{};
    if (tcgetattr(fd, &settings) == -1) {
        close(fd);
        throw runtime_error("Cannot read serial settings");
    }
    cfmakeraw(&settings);
    settings.c_cflag &= ~(CSIZE | PARENB | CSTOPB);
    settings.c_cflag |= CS8 | CREAD | CLOCAL;
#ifdef CRTSCTS
    settings.c_cflag &= ~CRTSCTS;
#endif
    settings.c_cc[VMIN] = 0;
    settings.c_cc[VTIME] = 0;
    if (cfsetispeed(&settings, B38400) == -1 ||
        cfsetospeed(&settings, B38400) == -1 ||
        tcsetattr(fd, TCSANOW, &settings) == -1) {
        close(fd);
        throw runtime_error("Cannot configure serial port");
    }
    // A previous receiver may have exited mid-transfer. Do not treat its queued
    // bytes as the capture requested by the next reset.
    if (tcflush(fd, TCIFLUSH) == -1) {
        close(fd);
        throw runtime_error("Cannot clear old serial input");
    }
    return fd;
}

// Find IMG0, decode its four-byte little-endian length, and keep exactly that payload.
// Return false while more bytes are needed; retain partial headers between reads.
bool parseBuffer(vector<uint8_t>& total_buf) {
    const uint8_t magic[] = {'I', 'M', 'G', '0'};
    const auto start = search(total_buf.begin(), total_buf.end(), begin(magic), end(magic));
    if (start == total_buf.end()) {
        // Discard startup messages, keeping enough bytes for a split IMG0 marker.
        if (total_buf.size() > 3)
            total_buf.erase(total_buf.begin(), total_buf.end() - 3);
        return false;
    }
    total_buf.erase(total_buf.begin(), start);
    if (total_buf.size() < 8) return false;

    // A reset can arrive while an old, interrupted frame is still being drained.
    // If that frame starts with non-JPEG data, prefer a later IMG0 header whose
    // payload starts with the JPEG marker. Never scan inside a JPEG already in progress.
    if (total_buf.size() >= 10 && (total_buf[8] != 0xff || total_buf[9] != 0xd8)) {
        auto next = total_buf.begin() + 4;
        while ((next = search(next, total_buf.end(), begin(magic), end(magic))) != total_buf.end()) {
            if (total_buf.end() - next < 10) break;
            if (next[8] == 0xff && next[9] == 0xd8) {
                cout << "Discarding " << next - total_buf.begin()
                     << " bytes from an interrupted capture; receiving the fresh image." << '\n';
                total_buf.erase(total_buf.begin(), next);
                return parseBuffer(total_buf);
            }
            ++next;
        }
    }
    const uint32_t data_length = static_cast<uint32_t>(total_buf[4])
        | (static_cast<uint32_t>(total_buf[5]) << 8)
        | (static_cast<uint32_t>(total_buf[6]) << 16)
        | (static_cast<uint32_t>(total_buf[7]) << 24);
    // Reject damaged headers that advertise an unreasonable image size.
    if (data_length == 0 || data_length > 16 * 1024 * 1024)
        throw runtime_error("Invalid image byte count: " + to_string(data_length));
    if (total_buf.size() - 8 < data_length) return false;
    total_buf.erase(total_buf.begin(), total_buf.begin() + 8);
    total_buf.resize(data_length); // Exclude any trailing status messages.
    return true;
}

// Show the board's startup messages and fail immediately on a firmware error.
// Stop reading text at IMG0 so JPEG bytes are never treated as status messages.
void report_startup_status(const uint8_t* bytes, size_t count,
                           string& pending, bool& image_started) {
    if (image_started) return;
    pending.append(reinterpret_cast<const char*>(bytes), count);
    while (true) {
        const auto header = pending.find("IMG0");
        const auto newline = pending.find('\n');
        if (header != string::npos && (newline == string::npos || header < newline)) {
            image_started = true;
            pending.clear();
            return;
        }
        if (newline == string::npos) {
            if (pending.size() > 1024) pending.erase(0, pending.size() - 3);
            return;
        }

        string line = pending.substr(0, newline);
        pending.erase(0, newline + 1);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        // Stale binary data can precede startup; do not print it to the terminal.
        if (line.empty() || !all_of(line.begin(), line.end(), [](unsigned char c) {
                return c == '\t' || (c >= 0x20 && c <= 0x7e);
            })) continue;
        if (line.rfind("ARDUCAM_ERROR ", 0) == 0)
            throw runtime_error(line.substr(14));
        cout << "Board: " << line << endl;
    }
}

// Receive one image across any number of serial reads. Stop at the advertised byte
// count instead of waiting for the board to close its connection (it stays open).
void read_data(int fd, vector<uint8_t>& total_buf) {
    total_buf.clear();
    string startup_status;
    bool image_started = false;
    uint8_t buf[512];
    const int TIMEOUT_MS = 30000; // Allow time to reset the board and capture.
    pollfd event{fd, POLLIN, 0};
    while (true) {
        int ready = poll(&event, 1, TIMEOUT_MS);
        if (ready < 0) {
            if (errno == EINTR) continue;
            throw runtime_error(string("Serial poll failed: ") + strerror(errno));
        }
        if (ready == 0)
            throw runtime_error("Timed out waiting for a complete image; reset the board and try again");
        if (event.revents & (POLLERR | POLLNVAL))
            throw runtime_error("Serial connection failed");
        const ssize_t count = read(fd, buf, sizeof(buf));
        if (count < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                if (event.revents & POLLHUP)
                    throw runtime_error("Serial connection closed before the image was complete");
                continue;
            }
            throw runtime_error(string("Serial read failed: ") + strerror(errno));
        }
        if (count == 0)
            throw runtime_error("Serial connection closed before the image was complete");
        report_startup_status(buf, static_cast<size_t>(count), startup_status, image_started);
        total_buf.insert(total_buf.end(), buf, buf + count);
        if (parseBuffer(total_buf)) return;
        if (event.revents & POLLHUP)
            throw runtime_error("Serial connection closed before the image was complete");
    }
}

// Write binary bytes to a new numbered file, preserving previous captures.
filesystem::path save_bytes(const vector<uint8_t>& bytes, const string& extension) {
    const filesystem::path folder = "photos";
    filesystem::create_directories(folder);
    filesystem::path filename;
    size_t number = 1;
    do {
        filename = folder / ("capture_" + to_string(number++) + extension);
    } while (filesystem::exists(filename));
    ofstream output(filename, ios::binary);
    output.exceptions(ios::failbit | ios::badbit);
    if (!bytes.empty())
        output.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<streamsize>(bytes.size()));
    output.close();
    return filesystem::absolute(filename);
}

// Extract the JPEG from the full FIFO payload, allowing padding around its markers.
// Save the image in photos/ or report a missing or incomplete JPEG.
filesystem::path save_picture(const vector<uint8_t>& total_buf) {
    const uint8_t start_marker[] = {0xff, 0xd8};
    const uint8_t end_marker[] = {0xff, 0xd9};
    const auto start = search(total_buf.begin(), total_buf.end(),
                              begin(start_marker), end(start_marker));
    const auto finish = start == total_buf.end() ? total_buf.end() :
        search(start + 2, total_buf.end(), begin(end_marker), end(end_marker));

    if (finish == total_buf.end())
        throw runtime_error("No complete JPEG received");

    const vector<uint8_t> jpeg(start, finish + 2);
    return save_bytes(jpeg, ".jpg");
}

// Listen for one capture, save it, and close the serial port on success or failure.
int main(int argc, char** argv) {
    int fd = -1;
    try {
        if (argc > 2) throw runtime_error("Usage: ./receiver [serial-port]");
        const char* port = argc == 2 ? argv[1] : "/dev/cu.usbmodem1102";
        fd = open_serial(port);
        cout << "Listening on " << port << ". Reset the board to capture an image." << endl;
        vector<uint8_t> total_buf;
        read_data(fd, total_buf);
        close(fd);
        fd = -1;
        const auto filename = save_picture(total_buf);
        cout << "Received " << total_buf.size() << " payload bytes. Saved JPEG to " << filename << '\n';
        return 0;
    } catch (const exception& error) {
        if (fd != -1) close(fd);
        cerr << "Capture failed: " << error.what() << '\n';
        return 1;
    }
}
