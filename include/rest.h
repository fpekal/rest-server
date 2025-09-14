#pragma once
#include <functional>
#include <unistd.h>

#include "http.h"
#include "tcp-server.h"

class Endpoint {
public:
  std::map<HTTP::Method, std::function<HTTP(const HTTP &)>> methods;
  std::map<std::string, std::shared_ptr<Endpoint>> endpoints;

  Endpoint &operator[](const std::string &key) {
    auto found = endpoints.find(key);
    if (found == endpoints.end()) {
      endpoints[key] = std::make_shared<Endpoint>();
    }
    return *endpoints[key];
  }

  HTTP call(HTTP request) {
    auto it = std::min(request.request.path.find("/", 1),
                       request.request.path.find("?"));
    std::string part = request.request.path.substr(1, it - 1);

    for (auto &endpoint : endpoints) {
      if (endpoint.first == part) {
        auto request_part = request;
        if (it == std::string::npos) {
          request_part.request.path = "/";
        } else {
          request_part.request.path = request.request.path.substr(it);
        }
        return endpoint.second->call(request_part);
      }
    }

    for (auto &method : methods) {
      if (method.first == request.request.method) {
        return method.second(request);
      }
    }

    HTTP default_response;
    default_response.type = HTTP::Type::RESPONSE;
    default_response.response.version = "HTTP/1.1";
    default_response.response.status = 404;
    default_response.response.reason = "Not Found";
    default_response.headers["Connection"] = "close";
    default_response.body = "Not Found";
    default_response.headers["Content-Length"] =
        std::to_string(default_response.body.size());
    return default_response;
  }
};

void REST_client_handler(std::shared_ptr<Endpoint> endpoint, int client_fd) {
  std::string packet;
  size_t known_size = -1;

  while (true) {
    char buffer[1024]{0};

    int size = read(client_fd, buffer, 1024);
    if (size == 0)
      return;
    if (size == -1)
      throw "error";
    packet.append(buffer, size);

    if (known_size == -1) {
      // We still don't know how large will be the whole packet
      size_t headers_end = packet.find("\r\n\r\n");

      if (headers_end ==
          std::string::npos) // Still there are more headers to receive
        continue;

      constexpr static size_t cl_header_length =
          std::string{"Content-Length: "}.length();

      size_t cl_begin = packet.find("Content-Length: ");
      if (cl_begin >= headers_end) {
        // Content-Length is in the next received packet
        known_size =
            headers_end + 4; // set known_size to the end of the current packet
      } else {
        size_t cl_end = packet.find("\r\n", cl_begin);
        std::from_chars(packet.c_str() + cl_begin + cl_header_length,
                        packet.c_str() + cl_end,
                        known_size); // Get body size from Content-Length
        if (known_size == -1)
          return;
        known_size += headers_end + 4; // Add the length of all headers
      }
    }

    if (known_size != -1) { // known_size could change
      if (packet.length() < known_size)
        continue; // Not entire body is sent yet

      // Extract the packet
      std::string full_packet = packet.substr(0, known_size);
      packet = packet.substr(known_size);
      known_size = -1;

      HTTP request;
      request.parse(full_packet);

      HTTP response = endpoint->call(request);

      std::string response_str = response.to_string();
      write(client_fd, response_str.c_str(), response_str.length());
    }
  }
}

auto create_REST_server(int port, std::shared_ptr<Endpoint> endpoint) {
  return tcp_server(std::bind_front(REST_client_handler, endpoint), port);
}
