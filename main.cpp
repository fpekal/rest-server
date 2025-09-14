#include <charconv>
#include <memory>
#include <string>

#include "include/http.h"
#include "include/rest.h"
#include "include/tcp-server.h"

int main() {
  std::shared_ptr<Endpoint> rest = std::make_shared<Endpoint>();

  rest->methods[HTTP::GET] = [](const HTTP &request) {
    HTTP response;
    response.type = HTTP::RESPONSE;
    response.body = "Body of a response";
    response.headers["Content-Length"] = std::to_string(response.body.length());
    response.headers["Connection"] = "close";

    return response;
  };

  auto data_endpoint = rest->endpoints["data"] = std::make_shared<Endpoint>();
  data_endpoint->methods[HTTP::GET] = [](const HTTP &request) {
    HTTP response;
    response.type = HTTP::RESPONSE;
    response.body = "Data endpoint";
    response.headers["Content-Length"] = std::to_string(response.body.length());
    response.headers["Connection"] = "close";

    return response;
  };

  auto server = create_REST_server(4721, rest);
}
