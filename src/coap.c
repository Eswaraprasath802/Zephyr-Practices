#include <zephyr/kernel.h>  #the path is already included in the project so no need of error
#include <zephyr/net/socket.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/wifi_mgmt.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/dhcpv4.h>
#include <zephyr/net/coap.h>
#include <zephyr/logging/log.h>

#include <string.h>
#include <errno.h>

LOG_MODULE_REGISTER(coap_server, LOG_LEVEL_INF);

#define WIFI_SSID     "realme P1 5G"
#define WIFI_PASSWORD "CH3COONA"
#define COAP_PORT     5683
#define BUF_SIZE      256

static void wifi_connect(struct net_if *iface)
{
    struct wifi_connect_req_params wifi = {0};

    wifi.ssid = WIFI_SSID;
    wifi.ssid_length = strlen(WIFI_SSID);
    wifi.psk = WIFI_PASSWORD;
    wifi.psk_length = strlen(WIFI_PASSWORD);
    wifi.security = WIFI_SECURITY_TYPE_PSK;
    wifi.channel = WIFI_CHANNEL_ANY;
    wifi.band = WIFI_FREQ_BAND_2_4_GHZ;

    k_sleep(K_SECONDS(2));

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
    LOG_INF("CoAP server at coap://%s/hello", ip_str);
}

static void handle_request(int sock, uint8_t *data, int len,
                           struct sockaddr *client, socklen_t client_len)
{
    struct coap_packet request, reply;
    struct coap_option path[2];
    uint8_t token[COAP_TOKEN_MAX_LEN];
    uint8_t reply_buf[BUF_SIZE];
    const char *payload = "Hello Laptop";

    if (coap_packet_parse(&request, data, len, NULL, 0) < 0) {
        LOG_WRN("Invalid CoAP packet");
        return;
    }

    uint8_t method = coap_header_get_code(&request);

    if (method == COAP_CODE_EMPTY) {
        return;
    }

    uint8_t type = coap_header_get_type(&request);
    uint8_t token_len = coap_header_get_token(&request, token);
    int count = coap_find_options(&request, COAP_OPTION_URI_PATH, path, 2);
    uint8_t code = COAP_RESPONSE_CODE_CONTENT;

    if (count != 1 || path[0].len != 5 || memcmp(path[0].value, "hello", 5) != 0) {
        code = COAP_RESPONSE_CODE_NOT_FOUND;
    } else if (method != COAP_METHOD_GET) {
        code = COAP_RESPONSE_CODE_NOT_ALLOWED;
    }

    bool confirmable = (type == COAP_TYPE_CON);

    int ret = coap_packet_init(&reply, reply_buf, sizeof(reply_buf),
                               COAP_VERSION_1,
                               confirmable ? COAP_TYPE_ACK : COAP_TYPE_NON_CON,
                               token_len, token, code,
                               confirmable ? coap_header_get_id(&request)
                                           : coap_next_id());
    if (ret < 0) {
        return;
    }

    if (code == COAP_RESPONSE_CODE_CONTENT) {
        coap_packet_append_payload_marker(&reply);
        coap_packet_append_payload(&reply, (const uint8_t *)payload,
                                   strlen(payload));
    }

    zsock_sendto(sock, reply.data, reply.offset, 0, client, client_len);
    LOG_INF("Request answered");
}

int main(void)
{
    struct net_if *iface = net_if_get_default();

    if (iface == NULL) {
        LOG_ERR("No network interface");
        return -1;
    }

    wifi_connect(iface);

    int sock = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (sock < 0) {
        LOG_ERR("Socket failed: %d", errno);
        return -1;
    }

    struct sockaddr_in addr = {0};

    addr.sin_family = AF_INET;
    addr.sin_port = htons(COAP_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (zsock_bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        LOG_ERR("Bind failed: %d", errno);
        zsock_close(sock);
        return -1;
    }

    while (1) {
        uint8_t buf[BUF_SIZE];
        struct sockaddr client;
        socklen_t client_len = sizeof(client);

        int len = zsock_recvfrom(sock, buf, sizeof(buf), 0, &client, &client_len);

        if (len > 0) {
            handle_request(sock, buf, len, &client, client_len);
        }
    }

    return 0;
}
