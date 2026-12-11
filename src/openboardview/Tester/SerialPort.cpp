#include "SerialPort.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace Tester {

#ifdef _WIN32

SerialPort::SerialPort() : handle_(INVALID_HANDLE_VALUE) {}
SerialPort::~SerialPort() {
	Close();
}

bool SerialPort::IsOpen() const {
	return handle_ != INVALID_HANDLE_VALUE;
}

bool SerialPort::Open(const std::string &name, int baud, std::string &error) {
	Close();
	std::string path = name.compare(0, 4, "\\\\.\\") == 0 ? name : "\\\\.\\" + name;
	HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) {
		error = "cannot open " + name + " (error " + std::to_string(GetLastError()) + ")";
		return false;
	}
	DCB dcb;
	memset(&dcb, 0, sizeof(dcb));
	dcb.DCBlength = sizeof(dcb);
	GetCommState(h, &dcb);
	dcb.BaudRate     = baud;
	dcb.ByteSize     = 8;
	dcb.Parity       = NOPARITY;
	dcb.StopBits     = ONESTOPBIT;
	dcb.fBinary      = TRUE;
	dcb.fParity      = FALSE;
	dcb.fOutxCtsFlow = FALSE;
	dcb.fOutxDsrFlow = FALSE;
	dcb.fDtrControl  = DTR_CONTROL_DISABLE;
	dcb.fRtsControl  = RTS_CONTROL_DISABLE;
	dcb.fOutX        = FALSE;
	dcb.fInX         = FALSE;
	if (!SetCommState(h, &dcb)) {
		error = "cannot configure " + name;
		CloseHandle(h);
		return false;
	}
	SetupComm(h, 1 << 16, 1 << 12);
	handle_ = h;
	rxBuf_.clear();
	return true;
}

void SerialPort::Close() {
	if (handle_ != INVALID_HANDLE_VALUE) CloseHandle((HANDLE)handle_);
	handle_ = INVALID_HANDLE_VALUE;
	rxBuf_.clear();
}

bool SerialPort::Write(const std::string &data) {
	if (!IsOpen()) return false;
	DWORD written = 0;
	return WriteFile((HANDLE)handle_, data.data(), (DWORD)data.size(), &written, nullptr) && written == data.size();
}

int SerialPort::ReadSome(char *buf, int len, int timeoutMs) {
	COMMTIMEOUTS to;
	memset(&to, 0, sizeof(to));
	to.ReadIntervalTimeout        = MAXDWORD;
	to.ReadTotalTimeoutMultiplier = MAXDWORD;
	to.ReadTotalTimeoutConstant   = timeoutMs > 0 ? timeoutMs : 1;
	SetCommTimeouts((HANDLE)handle_, &to);
	DWORD got = 0;
	if (!ReadFile((HANDLE)handle_, buf, len, &got, nullptr)) return -1;
	return (int)got;
}

void SerialPort::Flush() {
	if (IsOpen()) PurgeComm((HANDLE)handle_, PURGE_RXCLEAR);
	rxBuf_.clear();
}

std::vector<std::string> SerialPort::ListPorts() {
	std::vector<std::string> ports;
	HKEY key;
	if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &key) == ERROR_SUCCESS) {
		for (DWORD i = 0;; i++) {
			char name[256], value[256];
			DWORD nlen = sizeof(name), vlen = sizeof(value), type = 0;
			if (RegEnumValueA(key, i, name, &nlen, nullptr, &type, (LPBYTE)value, &vlen) != ERROR_SUCCESS) break;
			if (type == REG_SZ) ports.push_back(std::string(value));
		}
		RegCloseKey(key);
	}
	std::sort(ports.begin(), ports.end(), [](const std::string &a, const std::string &b) {
		if (a.size() != b.size()) return a.size() < b.size();
		return a < b;
	});
	return ports;
}

#else // POSIX

SerialPort::SerialPort() : fd_(-1) {}
SerialPort::~SerialPort() {
	Close();
}

bool SerialPort::IsOpen() const {
	return fd_ >= 0;
}

bool SerialPort::Open(const std::string &name, int baud, std::string &error) {
	Close();
	int fd = ::open(name.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
	if (fd < 0) {
		error = "cannot open " + name + ": " + strerror(errno);
		return false;
	}
	termios t;
	if (tcgetattr(fd, &t) != 0) {
		error = "not a serial port: " + name;
		::close(fd);
		return false;
	}
	cfmakeraw(&t);
	t.c_cflag |= CLOCAL | CREAD;
	t.c_cflag &= ~(CRTSCTS | HUPCL | CSTOPB);
	t.c_cc[VMIN]  = 0;
	t.c_cc[VTIME] = 0;
	speed_t sp;
#if defined(__linux__)
	switch (baud) {
		case 115200: sp = B115200; break;
		case 230400: sp = B230400; break;
		case 460800: sp = B460800; break;
		default: sp = B921600; break;
	}
#else
	sp = (speed_t)baud;
#endif
	cfsetispeed(&t, sp);
	cfsetospeed(&t, sp);
	if (tcsetattr(fd, TCSANOW, &t) != 0) {
		error = "cannot set baud rate on " + name;
		::close(fd);
		return false;
	}
	int bits = TIOCM_DTR | TIOCM_RTS;
	ioctl(fd, TIOCMBIC, &bits);
	fd_ = fd;
	rxBuf_.clear();
	return true;
}

void SerialPort::Close() {
	if (fd_ >= 0) ::close(fd_);
	fd_ = -1;
	rxBuf_.clear();
}

bool SerialPort::Write(const std::string &data) {
	if (fd_ < 0) return false;
	size_t off = 0;
	while (off < data.size()) {
		ssize_t n = ::write(fd_, data.data() + off, data.size() - off);
		if (n < 0) {
			if (errno == EAGAIN) {
				pollfd p = {fd_, POLLOUT, 0};
				poll(&p, 1, 100);
				continue;
			}
			return false;
		}
		off += n;
	}
	return true;
}

int SerialPort::ReadSome(char *buf, int len, int timeoutMs) {
	pollfd p = {fd_, POLLIN, 0};
	int r    = poll(&p, 1, timeoutMs);
	if (r < 0) return -1;
	if (r == 0) return 0;
	if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) return -1;
	ssize_t n = ::read(fd_, buf, len);
	if (n < 0) return errno == EAGAIN ? 0 : -1;
	return (int)n;
}

void SerialPort::Flush() {
	if (fd_ >= 0) tcflush(fd_, TCIFLUSH);
	rxBuf_.clear();
}

std::vector<std::string> SerialPort::ListPorts() {
	std::vector<std::string> ports;
	DIR *d = opendir("/dev");
	if (!d) return ports;
	while (dirent *e = readdir(d)) {
		std::string n = e->d_name;
		if (n.compare(0, 6, "ttyUSB") == 0 || n.compare(0, 6, "ttyACM") == 0 || n.compare(0, 8, "cu.usbse") == 0 ||
		    n.compare(0, 7, "cu.wchu") == 0 || n.compare(0, 9, "cu.SLAB_U") == 0)
			ports.push_back("/dev/" + n);
	}
	closedir(d);
	std::sort(ports.begin(), ports.end());
	return ports;
}

#endif

bool SerialPort::ReadLine(std::string &line, int timeoutMs) {
	if (!IsOpen()) return false;
	auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
	for (;;) {
		size_t nl = rxBuf_.find('\n');
		if (nl != std::string::npos) {
			line = rxBuf_.substr(0, nl);
			rxBuf_.erase(0, nl + 1);
			while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
			return true;
		}
		auto now = std::chrono::steady_clock::now();
		if (now >= deadline) return false;
		int left = (int)std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
		char buf[512];
		int n = ReadSome(buf, sizeof(buf), std::max(1, std::min(left, 50)));
		if (n < 0) return false;
		rxBuf_.append(buf, n);
		if (rxBuf_.size() > (1 << 16)) rxBuf_.erase(0, rxBuf_.size() - (1 << 15));
	}
}

} // namespace Tester
