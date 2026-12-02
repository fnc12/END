#include "agent/agent_server.h"

#include "agent/json/answer_json.h"
#include "agent/json/json_text.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#include "hv/hlog.h"
#include "hv/hloop.h"
#include "hv/hsocket.h"

#include <nlohmann/json.hpp>

#ifndef _WIN32
#include <fcntl.h>
#endif

#include <algorithm>
#include <cctype>
#include <charconv>
#include <stdexcept>

extern "C" void end_editor_agent_loop_adopt(hloop_t* loop);  // agent_loop.c

namespace end_editor::agent {

    namespace {
        constexpr std::size_t maxHead = 16 * 1024;  // request line and headers
        constexpr std::size_t maxBody = 1024 * 1024;
        constexpr std::size_t maxConnections = 32;

        std::string_view reason(int status) {
            switch (status) {
                case 100:
                    return "Continue";
                case 200:
                    return "OK";
                case 202:
                    return "Accepted";
                case 400:
                    return "Bad Request";
                case 403:
                    return "Forbidden";
                case 404:
                    return "Not Found";
                case 405:
                    return "Method Not Allowed";
                case 409:
                    return "Conflict";
                case 413:
                    return "Payload Too Large";
                case 431:
                    return "Request Header Fields Too Large";
                case 500:
                    return "Internal Server Error";
                case 501:
                    return "Not Implemented";
                case 503:
                    return "Service Unavailable";
                case 505:
                    return "HTTP Version Not Supported";
                default:
                    if (status < 400) {
                        return "OK";
                    }
                    return "Error";
            }
        }

        bool equalNoCase(std::string_view left, std::string_view right) {
            return left.size() == right.size() &&
                   std::equal(left.begin(), left.end(), right.begin(), [](char leftCharacter, char rightCharacter) {
                       return std::tolower(static_cast<unsigned char>(leftCharacter)) ==
                              std::tolower(static_cast<unsigned char>(rightCharacter));
                   });
        }

        std::string_view trim(std::string_view text) {
            while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
                text.remove_prefix(1);
            }
            while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
                text.remove_suffix(1);
            }
            return text;
        }

        // 127.0.0.1 or localhost, with or without a port: what a local program sends. Anything else
        // is a browser that resolved another name to this machine (DNS rebinding).
        bool localHost(std::string_view host) {
            const auto colon = host.rfind(':');
            if (colon != std::string_view::npos && host.find(']') == std::string_view::npos) {
                host = host.substr(0, colon);
            }
            return host == "127.0.0.1" || equalNoCase(host, "localhost") || host == "[::1]";
        }

        // Keeps the game a Play starts (posix_spawn) from inheriting the server's sockets.
        void closeOnExec(hio_t* io) {
#ifndef _WIN32
            const int descriptor = hio_fd(io);
            const int flags = fcntl(descriptor, F_GETFD);
            if (flags >= 0) {
                fcntl(descriptor, F_SETFD, flags | FD_CLOEXEC);
            }
#else
            (void)io;
#endif
        }
    }

    AgentServer::AgentServer(std::uint16_t port) {
        // libhv logs to a file in the working folder by default; the editor reports its own errors.
        hlog_disable();
        this->loop = hloop_new(0);
        if (!this->loop) {
            throw std::runtime_error("cannot create the event loop");
        }
        this->listener = hloop_create_tcp_server(this->loop, "127.0.0.1", port, &AgentServer::onAccept);
        if (!this->listener) {
            hloop_free(&this->loop);
            throw std::runtime_error("cannot listen on 127.0.0.1:" + std::to_string(port));
        }
        hevent_set_userdata(this->listener, this);
        closeOnExec(this->listener);
        this->boundPort = sockaddr_port(reinterpret_cast<sockaddr_u*>(hio_localaddr(this->listener)));
    }

    AgentServer::~AgentServer() {
        end_editor_agent_loop_adopt(this->loop);
        // Closes the listener and every connection (onClose forgets them).
        hloop_free(&this->loop);
    }

    std::uint16_t AgentServer::port() const {
        return this->boundPort;
    }

    bool AgentServer::connected(ConnectionId connectionId) const {
        return this->connections.count(connectionId) > 0;
    }

    void AgentServer::poll() {
        end_editor_agent_loop_adopt(this->loop);
        // Never waits (timeout 0). A connection accepted in one pass is read in the next, so a few
        // passes while there are callbacks: a new client's request is answered in one update.
        for (int pass = 0; pass < 3 && hloop_process_events(this->loop, 0) > 0; ++pass) {
        }
    }

    std::optional<HttpRequest> AgentServer::next() {
        if (this->requests.empty()) {
            return std::nullopt;
        }
        auto httpRequest = std::move(this->requests.front());
        this->requests.pop_front();
        return httpRequest;
    }

    void AgentServer::onAccept(hio_t* io) {
        auto& agentServer = *static_cast<AgentServer*>(hevent_userdata(io));  // the listener's, copied by libhv
        if (agentServer.connections.size() >= maxConnections) {
            hio_close(io);
            return;
        }
        closeOnExec(io);
        hio_setcb_read(io, &AgentServer::onRead);
        hio_setcb_close(io, &AgentServer::onClose);
        Connection connection;
        connection.io = io;
        agentServer.connections.emplace(hio_id(io), std::move(connection));
        hio_read(io);
    }

    void AgentServer::onRead(hio_t* io, void* data, int size) {
        auto& agentServer = *static_cast<AgentServer*>(hevent_userdata(io));
        const ConnectionId connectionId = hio_id(io);
        const auto found = agentServer.connections.find(connectionId);
        if (found == agentServer.connections.end() || size <= 0) {
            return;
        }
        auto& connection = found->second;
        if (connection.buffer.size() + std::size_t(size) > maxHead + maxBody) {
            agentServer.fail(connection, 413, "too_large");
            return;
        }
        connection.buffer.append(static_cast<const char*>(data), std::size_t(size));
        if (!connection.busy) {
            agentServer.readRequest(connectionId, connection);
        }
    }

    void AgentServer::onClose(hio_t* io) {
        auto* agentServer = static_cast<AgentServer*>(hevent_userdata(io));
        if (agentServer) {
            agentServer->connections.erase(hio_id(io));
        }
    }

    void AgentServer::readRequest(ConnectionId connectionId, Connection& connection) {
        const std::string_view buffer = connection.buffer;
        const auto headEnd = buffer.find("\r\n\r\n");
        if (headEnd == std::string_view::npos || headEnd > maxHead) {
            if (buffer.size() > maxHead) {
                this->fail(connection, 431, "headers_too_large");
            }
            return;
        }
        // "METHOD /target HTTP/1.1"
        const auto lineEnd = buffer.find("\r\n");
        const auto line = buffer.substr(0, lineEnd);
        const auto space = line.find(' ');
        const auto lastSpace = line.rfind(' ');
        if (space == std::string_view::npos || lastSpace == space) {
            this->fail(connection, 400, "bad_request_line");
            return;
        }
        const auto methodName = line.substr(0, space);
        const auto target = line.substr(space + 1, lastSpace - space - 1);
        const auto version = line.substr(lastSpace + 1);
        if (version != "HTTP/1.1" && version != "HTTP/1.0") {
            this->fail(connection, 505, "http_version");
            return;
        }
        if (target.empty() || target.front() != '/') {
            this->fail(connection, 400, "bad_target");
            return;
        }

        std::size_t contentLength = 0;
        bool expectContinue = false;
        bool keepAlive = version == "HTTP/1.1";
        bool hasHost = false;
        std::size_t at = lineEnd + 2;
        while (at < headEnd) {
            const auto end = buffer.find("\r\n", at);
            const auto header = buffer.substr(at, end - at);
            at = end + 2;
            const auto colon = header.find(':');
            if (colon == std::string_view::npos) {
                this->fail(connection, 400, "bad_header");
                return;
            }
            const auto name = header.substr(0, colon);
            const auto value = trim(header.substr(colon + 1));
            if (equalNoCase(name, "Content-Length")) {
                const auto [last, error] = std::from_chars(value.data(), value.data() + value.size(), contentLength);
                if (value.empty() || error != std::errc() || last != value.data() + value.size()) {
                    this->fail(connection, 400, "bad_content_length");
                    return;
                }
            } else if (equalNoCase(name, "Transfer-Encoding")) {
                this->fail(connection, 501, "send_content_length");  // no chunked bodies
                return;
            } else if (equalNoCase(name, "Connection")) {
                if (equalNoCase(value, "close")) {
                    keepAlive = false;
                } else if (equalNoCase(value, "keep-alive")) {
                    keepAlive = true;
                }
            } else if (equalNoCase(name, "Expect")) {
                expectContinue = equalNoCase(value, "100-continue");
            } else if (equalNoCase(name, "Origin")) {
                this->fail(connection, 403, "browser_request");
                return;
            } else if (equalNoCase(name, "Host")) {
                hasHost = true;
                if (!localHost(value)) {
                    this->fail(connection, 403, "not_local_host");
                    return;
                }
            }
        }
        if (!hasHost && version == "HTTP/1.1") {
            this->fail(connection, 400, "missing_host");
            return;
        }
        if (contentLength > maxBody) {
            this->fail(connection, 413, "too_large");
            return;
        }
        const auto bodyStart = headEnd + 4;
        if (buffer.size() < bodyStart + contentLength) {
            if (expectContinue && !connection.continued) {
                connection.continued = true;
                static constexpr std::string_view proceed = "HTTP/1.1 100 Continue\r\n\r\n";
                hio_write(connection.io, proceed.data(), proceed.size());
            }
            return;
        }

        HttpRequest httpRequest;
        httpRequest.connectionId = connectionId;
        if (methodName == "GET") {
            httpRequest.method = Method::get;
        } else if (methodName == "POST") {
            httpRequest.method = Method::post;
        }
        httpRequest.target.assign(target);
        httpRequest.body.assign(buffer.substr(bodyStart, contentLength));
        connection.buffer.erase(0, bodyStart + contentLength);
        connection.keepAlive = keepAlive;
        connection.continued = false;
        connection.busy = true;
        this->requests.push_back(std::move(httpRequest));
    }

    void AgentServer::write(Connection& connection, int status, std::string_view json) {
        std::string message;
        message.reserve(160 + json.size());
        message += "HTTP/1.1 ";
        char number[24];
        message.append(number, std::to_chars(number, number + sizeof(number), status).ptr);
        message += ' ';
        message += reason(status);
        message += "\r\nContent-Type: application/json; charset=utf-8\r\nCache-Control: no-store\r\nContent-Length: ";
        message.append(number, std::to_chars(number, number + sizeof(number), json.size()).ptr);
        if (connection.keepAlive) {
            message += "\r\nConnection: keep-alive\r\n\r\n";
        } else {
            message += "\r\nConnection: close\r\n\r\n";
        }
        message += json;
        // Sent now as far as the socket takes it; libhv keeps the rest for the next polls.
        hio_write(connection.io, message.data(), message.size());
    }

    void AgentServer::fail(Connection& connection, int status, std::string_view error) {
        connection.keepAlive = false;
        connection.busy = true;  // nothing more is read from it
        this->write(connection, status, jsonText(Json(Failure{std::string(error), std::nullopt, std::nullopt})));
        hio_close(connection.io);  // after the reply is written; `connection` may be gone now
    }

    void AgentServer::reply(ConnectionId connectionId, int status, std::string_view json) {
        const auto found = this->connections.find(connectionId);
        if (found == this->connections.end()) {
            return;
        }
        end_editor_agent_loop_adopt(this->loop);
        auto& connection = found->second;
        this->write(connection, status, json);
        connection.busy = false;
        if (!connection.keepAlive) {
            hio_close(connection.io);
            return;
        }
        // A request the client sent meanwhile (pipelined).
        this->readRequest(connectionId, connection);
    }
}
