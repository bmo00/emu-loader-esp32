// Test build only: see test_memory.cpp
#pragma once
#include "esp_http_server.h"

void testMemoryStart();  // first thing of a start
esp_err_t testMemoryApi(httpd_req_t * r);
esp_err_t testHttpsApi(httpd_req_t * r);
