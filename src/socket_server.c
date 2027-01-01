#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/wifi_mgmt.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/dhcpv4.h>
#include <zephyr/logging/log.h>

#include <string.h>
#include <errno.h>

LOG_MODULE_REGISTER(tcp_server, LOG_LEVEL_INF);

#define WIFI_SSID "realme P1 5G"
#define WIFI_PASSWORD "CH3COONA"
#define TCP_PORT 5000

int main(void)
{
    struct net_if *iface = net_if_get_default();

    if (iface == NULL) {
        LOG_ERR("No network interface");
        return -1;
    }

    /* 1. Connect ESP32 to Wi-Fi */
    struct wifi_connect_req_params wifi = {0};

    wifi.ssid = WIFI_SSID;
    wifi.ssid_length = strlen(WIFI_SSID);
    wifi.psk = WIFI_PASSWORD;
    wifi.psk_length = strlen(WIFI_PASSWORD);
    wifi.security = WIFI_SECURITY_TYPE_PSK;
    wifi.channel = WIFI_CHANNEL_ANY;
    wifi.band = WIFI_FREQ_BAND_2_4_GHZ;

    k_sleep(K_SECONDS(2)); /* let the Wi-Fi driver start */

    int ret = net_mgmt(NET_REQUEST_WIFI_CONNECT, iface, &wifi, sizeof(wifi));

    LOG_INF("Wi-Fi connect request: %d", ret);

    net_dhcpv4_start(iface);

    struct in_addr *ip;

    while ((ip = net_if_ipv4_get_global_addr(iface, NET_ADDR_PREFERRED)) == NULL) {
        LOG_INF("Waiting for IP...");
        k_sleep(K_SECONDS(2));
    }

    char ip_str[NET_IPV4_ADDR_LEN];

    net_addr_ntop(AF_INET, ip, ip_str, sizeof(ip_str));
    LOG_INF("ESP32 IP: %s", ip_str);

    /* 2. Create TCP socket */
    int server_sock = zsock_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (server_sock < 0) {
        LOG_ERR("Socket creation failed: %d", errno);
        return -1;
    }

    /* 3. Configure server address */
    struct sockaddr_in addr = {0};

    addr.sin_family = AF_INET;
    addr.sin_port = htons(TCP_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    /* 4. Bind socket */
    ret = zsock_bind(server_sock, (struct sockaddr *)&addr, sizeof(addr));

    if (ret < 0) {
        LOG_ERR("Bind failed: %d", errno);
        zsock_close(server_sock);
        return -1;
    }

    /* 5. Listen for client */
    ret = zsock_listen(server_sock, 1);

    if (ret < 0) {
        LOG_ERR("Listen failed: %d", errno);
        zsock_close(server_sock);
        return -1;
    }

    LOG_INF("TCP server listening on %s:%d", ip_str, TCP_PORT);

    /* 6. Accept laptop connection */
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);

    int client_sock = zsock_accept(server_sock,
                                   (struct sockaddr *)&client_addr,
                                   &client_len);

    if (client_sock < 0) {
        LOG_ERR("Accept failed: %d", errno);
        zsock_close(server_sock);
        return -1;
    }

    LOG_INF("Laptop connected");

    /* 7. Receive laptop message */
    char buffer[128] = {0};

    int received = zsock_recv(client_sock, buffer, sizeof(buffer) - 1, 0);

    if (received > 0) {
        buffer[received] = '\0';
        LOG_INF("Laptop says: %s", buffer);

        /* 8. Send response */
        const char *message = "Hello Laptop\n";

        zsock_send(client_sock, message, strlen(message), 0);
    }

    /* 9. Close sockets */
    zsock_close(client_sock);
    zsock_close(server_sock);

    return 0;
}