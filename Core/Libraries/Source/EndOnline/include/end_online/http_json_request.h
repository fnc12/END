#pragma once

#include <string>
#include <string_view>

namespace end_online {

    // One HTTP POST of a JSON body through libcurl, never blocking: start(), then update() from the
    // game's loop until done(). 15 seconds at most.
    class HttpJsonRequest {
      public:
        HttpJsonRequest();

        ~HttpJsonRequest();

        HttpJsonRequest(const HttpJsonRequest&) = delete;

        HttpJsonRequest& operator=(const HttpJsonRequest&) = delete;

        void start(std::string_view url, std::string body);

        void update();

        bool done() const;

        // The HTTP status, 0 when no answer came (failureText() says why).
        long status() const;

        const std::string& responseBody() const;

        const std::string& failureText() const;

        void cancel();

      private:
        static std::size_t receive(char* data, std::size_t size, std::size_t count, void* request);

        void* easyHandle = nullptr;
        void* multiHandle = nullptr;
        void* headerList = nullptr;
        std::string requestBody;
        std::string body;
        std::string failure;
        long statusCode = 0;
        bool finished = false;
    };

}
