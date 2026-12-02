#pragma once

#include "agent/connection_id.h"
#include "agent/http_request.h"

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

struct hloop_s;
struct hio_s;

namespace end_editor::agent {

    // The agent server's HTTP/1.1 transport on 127.0.0.1, built on libhv's event loop the way its
    // examples/tinyhttpd.c is (hloop_create_tcp_server, hio read, write and close callbacks), but
    // with no thread at all: poll() advances the loop once without waiting (hloop_process_events
    // with a timeout of 0) from the core's update, on the core's thread. Nothing blocks: reads and
    // writes are non-blocking, a reply that does not fit the socket is sent by later polls.
    //
    // A connection hands out one request at a time; what the client sends meanwhile waits in its
    // buffer until the request is replied (keep-alive and pipelining work, in order). A request may
    // be replied to any number of polls later (async answers): the connection stays open meanwhile.
    // Requests from a browser are refused (403): one with an Origin header (a web page's fetch or
    // form) or a Host other than 127.0.0.1 / localhost (DNS rebinding), so only local programs can
    // drive the editor.
    //
    // The request line and headers are read here, not by libhv's HTTP server: that server (its C++
    // part, http/server) runs its own event loops, on threads it starts or on the caller's thread
    // until it is stopped (http_server_run), and has no call that advances it once from someone
    // else's tick. The editor needs only a small part of HTTP (Content-Length bodies, keep-alive,
    // 100-continue, the checks above), which this class reads in one pass over the buffer.
    class AgentServer {
      public:
        // Listens on 127.0.0.1:`port` (0: a free port the system picks, see port()). Throws
        // std::runtime_error when it cannot.
        explicit AgentServer(std::uint16_t port);

        ~AgentServer();

        AgentServer(const AgentServer&) = delete;

        AgentServer& operator=(const AgentServer&) = delete;

        std::uint16_t port() const;

        // Accepts, reads and writes what is ready, without waiting. Complete requests are queued for
        // next().
        void poll();

        // The next complete request, in the order they came.
        std::optional<HttpRequest> next();

        // Answers a request handed out by next() with a JSON body. Nothing happens when its
        // connection is gone (the client gave up).
        void reply(ConnectionId connectionId, int status, std::string_view json);

        bool connected(ConnectionId connectionId) const;

      private:
        struct Connection {
            hio_s* io = nullptr;
            std::string buffer;  // received, not yet read as a request
            bool busy = false;  // a request was handed out and is not replied yet
            bool keepAlive = true;
            bool continued = false;  // "100 Continue" sent for the request being read
        };

        // libhv's callbacks (C function pointers); the server is the io's userdata.
        static void onAccept(hio_s* io);

        static void onRead(hio_s* io, void* data, int size);

        static void onClose(hio_s* io);

        // Reads the next request out of the buffer when it is complete.
        void readRequest(ConnectionId connectionId, Connection& connection);

        // An error status for a request that cannot be read, then the connection is closed.
        void fail(Connection& connection, int status, std::string_view error);

        void write(Connection& connection, int status, std::string_view json);

        hloop_s* loop = nullptr;

        hio_s* listener = nullptr;

        std::uint16_t boundPort = 0;

        std::unordered_map<ConnectionId, Connection> connections;

        std::deque<HttpRequest> requests;
    };
}
