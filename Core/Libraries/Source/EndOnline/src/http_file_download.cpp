#include "end_online/http_file_download.h"

#include "curl_defaults.h"

#include <curl/curl.h>

namespace end_online {

    HttpFileDownload::HttpFileDownload() = default;

    HttpFileDownload::~HttpFileDownload() {
        this->cancel();
    }

    void HttpFileDownload::start(std::string_view url, std::uint64_t maximumSize) {
        this->start(url, maximumSize, HttpDownloadOptions());
    }

    void HttpFileDownload::start(std::string_view url,
                                 std::uint64_t maximumSize,
                                 const HttpDownloadOptions& httpDownloadOptions) {
        this->cancel();
        this->received.clear();
        this->failure.clear();
        this->limit = maximumSize;
        this->statusCode = 0;
        this->finished = false;
        CURL* handle = curl_easy_init();
        CURLM* multiHandle = curl_multi_init();
        if (handle == nullptr || multiHandle == nullptr) {
            if (handle != nullptr) {
                curl_easy_cleanup(handle);
            }
            if (multiHandle != nullptr) {
                curl_multi_cleanup(multiHandle);
            }
            this->failure = "The network library could not start.";
            this->finished = true;
            return;
        }
        this->easyHandle = handle;
        this->multiHandle = multiHandle;
        const std::string address(url);
        curl_easy_setopt(handle, CURLOPT_URL, address.c_str());
        curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT, static_cast<long>(httpDownloadOptions.connectTimeout.count()));
        curl_easy_setopt(handle, CURLOPT_TIMEOUT, static_cast<long>(httpDownloadOptions.timeout.count()));
        curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(handle, CURLOPT_MAXREDIRS, 3L);
#if LIBCURL_VERSION_NUM >= 0x075500
        curl_easy_setopt(handle, CURLOPT_PROTOCOLS_STR, "https");
        curl_easy_setopt(handle, CURLOPT_REDIR_PROTOCOLS_STR, "https");
#endif
        curl_easy_setopt(handle, CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(maximumSize));
        curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, &HttpFileDownload::receive);
        curl_easy_setopt(handle, CURLOPT_WRITEDATA, this);
        CurlDefaults().apply(handle);
        if (!httpDownloadOptions.userAgent.empty()) {
            curl_easy_setopt(handle, CURLOPT_USERAGENT, httpDownloadOptions.userAgent.c_str());
        }
        curl_multi_add_handle(multiHandle, handle);
        this->update();
    }

    void HttpFileDownload::update() {
        if (this->finished || this->multiHandle == nullptr) {
            return;
        }
        int running = 0;
        curl_multi_perform(static_cast<CURLM*>(this->multiHandle), &running);
        int queued = 0;
        while (CURLMsg* message = curl_multi_info_read(static_cast<CURLM*>(this->multiHandle), &queued)) {
            if (message->msg != CURLMSG_DONE) {
                continue;
            }
            if (message->data.result == CURLE_OK) {
                curl_easy_getinfo(static_cast<CURL*>(this->easyHandle), CURLINFO_RESPONSE_CODE, &this->statusCode);
            } else {
                this->failure = curl_easy_strerror(message->data.result);
            }
            this->finished = true;
        }
    }

    bool HttpFileDownload::done() const {
        return this->finished;
    }

    long HttpFileDownload::status() const {
        return this->statusCode;
    }

    const std::string& HttpFileDownload::body() const {
        return this->received;
    }

    std::uint64_t HttpFileDownload::expectedSize() const {
        if (this->easyHandle == nullptr) {
            return 0;
        }
        curl_off_t length = -1;
        curl_easy_getinfo(static_cast<CURL*>(this->easyHandle), CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &length);
        return length > 0 ? static_cast<std::uint64_t>(length) : 0;
    }

    const std::string& HttpFileDownload::failureText() const {
        return this->failure;
    }

    void HttpFileDownload::cancel() {
        if (this->multiHandle != nullptr && this->easyHandle != nullptr) {
            curl_multi_remove_handle(static_cast<CURLM*>(this->multiHandle), static_cast<CURL*>(this->easyHandle));
        }
        if (this->easyHandle != nullptr) {
            curl_easy_cleanup(static_cast<CURL*>(this->easyHandle));
            this->easyHandle = nullptr;
        }
        if (this->multiHandle != nullptr) {
            curl_multi_cleanup(static_cast<CURLM*>(this->multiHandle));
            this->multiHandle = nullptr;
        }
    }

    std::size_t HttpFileDownload::receive(char* data, std::size_t size, std::size_t count, void* download) {
        auto& self = *static_cast<HttpFileDownload*>(download);
        const std::size_t length = size * count;
        if (self.received.size() + length > self.limit) {
            return 0;
        }
        self.received.append(data, length);
        return length;
    }

}
