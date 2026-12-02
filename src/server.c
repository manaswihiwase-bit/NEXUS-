#include <stdio.h>
#include <winsock2.h>
#include <string.h>

int send_all(SOCKET socket, const char *data, int length)
{
    int total_sent = 0;

    while (total_sent < length)
    {
        int bytes_sent = send(
            socket,
            data + total_sent,
            length - total_sent,
            0);

        if (bytes_sent == SOCKET_ERROR || bytes_sent == 0)
        {
            return -1;
        }

        total_sent += bytes_sent;
    }

    return total_sent;
}

int main()
{
    WSADATA wsa;

    // Step 1: Initialize Winsock
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        printf("Winsock initialization failed!\n");
        return 1;
    }

    printf("NEXUS: Winsock initialized successfully!\n");

    // Step 2: Create server socket
    SOCKET server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (server_socket == INVALID_SOCKET)
    {
        printf("Socket creation failed! Error: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    // Step 3: Configure server address
    struct sockaddr_in server_addr;

    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Step 4: Bind socket
    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) == SOCKET_ERROR)
    {
        printf("Binding failed! Error: %d\n", WSAGetLastError());

        closesocket(server_socket);
        WSACleanup();
        return 1;
    }

    printf("NEXUS: Socket bound to 127.0.0.1:8080\n");

    // Step 5: Listen for connections
    if (listen(server_socket, SOMAXCONN) == SOCKET_ERROR)
    {
        printf("Listening failed! Error: %d\n", WSAGetLastError());

        closesocket(server_socket);
        WSACleanup();
        return 1;
    }

    printf("NEXUS: Listening for incoming connections...\n");

    // Step 6: Accept multiple clients
    while (1)
    {
        SOCKET client_socket = accept(server_socket, NULL, NULL);

        if (client_socket == INVALID_SOCKET)
        {
            printf("Client connection failed! Error: %d\n", WSAGetLastError());
            continue;
        }

        printf("\nNEXUS: Client connected successfully!\n");

        // Step 7: Receive HTTP request
        char buffer[1024];

        int bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);

        if (bytes_received == SOCKET_ERROR)
        {
            printf("Receiving failed! Error: %d\n", WSAGetLastError());
        }
        else if (bytes_received == 0)
        {
            printf("Client disconnected.\n");
        }
        else
        {
            buffer[bytes_received] = '\0';

            printf("\nNEXUS RECEIVED:\n%s\n", buffer);

            char method[16];
            char path[256];
            char version[16];

            if (sscanf(buffer, "%15s %255s %15s", method, path, version) == 3)
            {
                printf("\n--- NEXUS REQUEST PARSER ---\n");
                printf("Method: %s\n", method);
                printf("Path: %s\n", path);
                printf("Version: %s\n", version);
            }
            else
            {
                printf("Invalid HTTP request line!\n");
            }

            // Step 8: Construct HTTP response
            // Step 8: Handle HTTP routes

            const char *body;
            const char *status = "200 OK";

            if (strcmp(path, "/") == 0)
            {
                body = "Hello from NEXUS!";
            }
            else if (strcmp(path, "/about") == 0)
            {
                body = "Welcome to NEXUS HTTP Server!";
            }
            else if (strcmp(path, "/health") == 0)
            {
                body = "NEXUS is running!";
            }
            else
            {
                status = "404 Not Found";
                body = "404 Not Found!";
            }

            char response[1024];

            int header_length = snprintf(
                response,
                sizeof(response),
                "HTTP/1.1 %s\r\n"
                "Content-Type: text/plain\r\n"
                "Content-Length: %d\r\n"
                "Connection: close\r\n"
                "\r\n",
                status,
                (int)strlen(body));

            if (header_length < 0 ||
                header_length >= (int)sizeof(response) ||
                header_length + (int)strlen(body) >= (int)sizeof(response))
            {
                printf("Response construction failed!\n");
            }
            else
            {
                memcpy(response + header_length, body, strlen(body));

                int response_length = header_length + (int)strlen(body);

                // Step 9: Send complete response
                int bytes_sent = send_all(
                    client_socket,
                    response,
                    response_length);

                if (bytes_sent == -1)
                {
                    printf("Sending failed! Error: %d\n", WSAGetLastError());
                }
                else
                {
                    printf("NEXUS: Complete HTTP response sent!\n");
                }
            }
        }

        // Step 10: Close individual client connection
        closesocket(client_socket);

        printf("NEXUS: Client connection closed.\n");
    }

    // Server cleanup (reached only if we later add a break)
    closesocket(server_socket);
    WSACleanup();

    return 0;
}