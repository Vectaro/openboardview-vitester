#pragma once

// Minimal blocking serial port for the V-I tester (Win32 + POSIX).
// Opened with DTR/RTS released so the ESP32 auto-reset circuit leaves the chip running.

#include <string>
#include <vector>

namespace Tester {

class SerialPort {
  public:
	SerialPort();
	~SerialPort();

	bool Open(const std::string &name, int baud, std::string &error);
	void Close();
	bool IsOpen() const;

	bool Write(const std::string &data);
	// Reads one line (without \r\n). Returns false on timeout or error.
	bool ReadLine(std::string &line, int timeoutMs);
	void Flush(); // drop everything already received

	static std::vector<std::string> ListPorts();

  private:
	int ReadSome(char *buf, int len, int timeoutMs); // -1 on error, 0 on timeout
	std::string rxBuf_;
#ifdef _WIN32
	void *handle_;
#else
	int fd_;
#endif
};

} // namespace Tester
