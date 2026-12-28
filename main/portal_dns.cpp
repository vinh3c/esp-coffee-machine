#include "portal_dns.h"
#include "board.h"

#include "dns_reply.h"

#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

namespace portal_dns {
namespace {
uint32_t address;

void serve(void *)
{
    const int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in local = {};
    local.sin_family = AF_INET;
    local.sin_port = htons(53);
    local.sin_addr.s_addr = address;
    if (fd < 0 || bind(fd, reinterpret_cast<sockaddr *>(&local), sizeof(local)) != 0) {
        ESP_LOGE("dns", "Setup page redirection is unavailable");
        if (fd >= 0) {
            close(fd);
        }
        vTaskDelete(nullptr);
        return;
    }
    uint8_t packet[512];
    while (true) {
        sockaddr_in peer = {};
        socklen_t peer_size = sizeof(peer);
        const int received = recvfrom(fd, packet, sizeof(packet), 0,
                                      reinterpret_cast<sockaddr *>(&peer), &peer_size);
        if (received < 0) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        const size_t size = dns_reply::build(packet, received, sizeof(packet),
                                             reinterpret_cast<const uint8_t *>(&address));
        if (size != 0) {
            sendto(fd, packet, size, 0, reinterpret_cast<sockaddr *>(&peer), peer_size);
        }
    }
}
}

void start(uint32_t ip)
{
    address = ip;
    ESP_ERROR_CHECK(xTaskCreatePinnedToCore(serve, "portal_dns", 4096, nullptr, 4, nullptr,
                                           board::wifi_core) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
}
