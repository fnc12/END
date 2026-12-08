#include "end_online/http_json_request.h"

#include "curl_defaults.h"

#include <curl/curl.h>

namespace end_online {

    namespace {

        constexpr std::size_t maximumResponseSize = 64 * 1024;

    }

    HttpJsonRequest::HttpJsonRequest() = default;

    HttpJsonRequest::~HttpJsonRequest() {
        this->cancel();
    }

    void HttpJsonRequest::start(std::string_view url, std::string body) {
        this->cancel();
        this->requestBody = std::move(body);
        this->body.clear();
        this->failure.clear();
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
        curl_slist* headers = curl_slist_append(nullptr, "Content-Type: application/json");
        headers = curl_slist_append(headers, "Accept: application/json");
        this->headerList = headers;
        curl_easy_setopt(handle, CURLOPT_URL, address.c_str());
        curl_easy_setopt(handle, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(handle, CURLOPT_POSTFIELDS, this->requestBody.c_str());
        curl_easy_setopt(handle, CURLOPT_POSTFIELDSIZE, static_cast<long>(this->requestBody.size()));
        curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(handle, CURLOPT_TIMEOUT, 15L);
        // The sign-in endpoints never redirect; a redirect could carry the body elsewhere.
        curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 0L);
        curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, &HttpJsonRequest::receive);
        curl_easy_setopt(handle, CURLOPT_WRITEDATA, this);
        CurlDefaults().apply(handle);
        curl_multi_add_handle(multiHandle, handle);
        this->update();
    }

    void HttpJsonRequest::update() {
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

    bool HttpJsonRequest::done() const {
        return this->finished;
    }

    long HttpJsonRequest::status() const {
        return this->statusCode;
    }

    const std::string& HttpJsonRequest::responseBody() const {
        return this->body;
    }

    const std::string& HttpJsonRequest::failureText() const {
        return this->failure;
    }

    void HttpJsonRequest::cancel() {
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
        if (this->headerList != nullptr) {
            curl_slist_free_all(static_cast<curl_slist*>(this->headerList));
            this->headerList = nullptr;
        }
    }

    std::size_t HttpJsonRequest::receive(char* data, std::size_t size, std::size_t count, void* request) {
        auto* self = static_cast<HttpJsonRequest*>(request);
        const std::size_t length = size * count;
        if (self->body.size() + length > maximumResponseSize) {
            return 0;
        }
        self->body.append(data, length);
        return length;
    }

}
