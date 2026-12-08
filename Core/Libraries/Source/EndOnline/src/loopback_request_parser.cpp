#include "end_online/loopback_request_parser.h"

#include "end_online/url_encoder.h"

namespace end_online {

    std::optional<LoopbackRequest> LoopbackRequestParser::parse(std::string_view requestHead) const {
        const std::string_view line = requestHead.substr(0, requestHead.find("\r\n"));
        const std::size_t firstSpace = line.find(' ');
        const std::size_t lastSpace = line.rfind(' ');
        if (firstSpace == std::string_view::npos || lastSpace == firstSpace ||
            line.substr(lastSpace + 1, 5) != "HTTP/") {
            return std::nullopt;
        }
        LoopbackRequest loopbackRequest;
        loopbackRequest.method = std::string(line.substr(0, firstSpace));
        const std::string_view target = line.substr(firstSpace + 1, lastSpace - firstSpace - 1);
        const std::size_t question = target.find('?');
        loopbackRequest.path = std::string(target.substr(0, question));
        if (loopbackRequest.path.empty() || loopbackRequest.path.front() != '/') {
            return std::nullopt;
        }
        if (question == std::string_view::npos) {
            return loopbackRequest;
        }
        std::string_view query = target.substr(question + 1);
        const UrlEncoder urlEncoder;
        while (!query.empty()) {
            const std::size_t ampersand = query.find('&');
            const std::string_view pair = query.substr(0, ampersand);
            query = ampersand == std::string_view::npos ? std::string_view() : query.substr(ampersand + 1);
            if (pair.empty()) {
                continue;
            }
            const std::size_t equals = pair.find('=');
            const auto name = urlEncoder.decode(pair.substr(0, equals));
            const auto value =
                urlEncoder.decode(equals == std::string_view::npos ? std::string_view() : pair.substr(equals + 1));
            if (!name || !value) {
                return std::nullopt;
            }
            loopbackRequest.query.insert_or_assign(*name, *value);
        }
        return loopbackRequest;
    }

}
