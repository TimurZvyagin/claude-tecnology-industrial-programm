#pragma once
#include "Http.h"

class UpstreamClient {
public:
    HttpResponse fetch(const HttpRequest& request) const;
};
