#pragma once

#include <sstream>
#include <streambuf>
#include <string>

// While it lives, what is written to std::cerr goes into it instead (the TEST_MAP lines a class under test prints).
class StandardErrorCapture {
  public:
    StandardErrorCapture();
    ~StandardErrorCapture();

    StandardErrorCapture(const StandardErrorCapture&) = delete;
    StandardErrorCapture& operator=(const StandardErrorCapture&) = delete;

    // Everything written so far.
    std::string text() const;

  private:
    std::ostringstream capturedStream;
    std::streambuf* originalBuffer = nullptr;
};
