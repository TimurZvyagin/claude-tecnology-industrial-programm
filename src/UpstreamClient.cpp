#include "UpstreamClient.h"

HttpResponse UpstreamClient::fetch(const HttpRequest& request) const {
    auto server = Socket::connectTo(request.host, request.port);
    server.sendAll(request.toString());
    return HttpResponse::read(server, request.method == "HEAD");
}
