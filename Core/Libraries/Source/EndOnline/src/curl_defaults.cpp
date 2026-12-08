#include "curl_defaults.h"

#include <curl/curl.h>

#include <filesystem>

namespace end_online {

    void CurlDefaults::apply(void* handle) const {
        CURL* easyHandle = static_cast<CURL*>(handle);
        curl_easy_setopt(easyHandle, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(easyHandle, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(easyHandle, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(easyHandle, CURLOPT_USERAGENT, "END");
#if defined(__linux__)
        for (const char* bundle : {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt",
                                   "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem"}) {
            std::error_code errorCode;
            if (std::filesystem::exists(bundle, errorCode)) {
                curl_easy_setopt(easyHandle, CURLOPT_CAINFO, bundle);
                break;
            }
        }
#endif
    }

}
