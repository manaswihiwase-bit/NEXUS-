#include <stdio.h>
#include <winsock2.h>
#include <string.h>

// Sends the complete response.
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

// Removes leading whitespace.
char *trim_left(char *text)
{
    while (*text == ' ' || *text == '\t')
    {
        text++;
    }

    return text;
}

// Removes trailing whitespace.
void trim_right(char *text)
{
    int length = (int)strlen(text);

    while (length > 0 &&
           (text[length - 1] == ' ' ||
            text[length - 1] == '\t'))
    {
        text[length - 1] = '\0';
        length--;
    }
}

// Parses individual HTTP headers.
int parse_headers(char *header_start)
{
    printf("\n--- NEXUS HEADER PARSER ---\n");

    char *current = header_start;
    int host_found = 0;

    while (current != NULL && *current != '\0')
    {
        char *line_end = strstr(current, "\r\n");

        if (line_end != NULL)
        {
            *line_end = '\0';
        }
        else
        {
            line_end = strchr(current, '\n');

            if (line_end != NULL)
            {
                *line_end = '\0';
            }
        }

        // Empty line means headers have ended.
        if (*current == '\0')
        {
            break;
        }

        char *colon = strchr(current, ':');

        if (colon != NULL)
        {
            *colon = '\0';

            char *name = trim_left(current);
            trim_right(name);

            char *value = trim_left(colon + 1);
            trim_right(value);

            printf("Header Name: %s\n", name);
            printf("Header Value: %s\n", value);

            if (_stricmp(name, "Host") == 0)
            {
                if (strlen(value) > 0)
                {
                    printf("NEXUS Host Identified: %s\n", value);
                    host_found = 1;
                }
                else
                {
                    printf("NEXUS: Empty Host header detected!\n");
                }
            }
        }
        else
        {
            printf("Invalid header line: %s\n", current);
        }

        if (line_end == NULL)
        {
            break;
        }

        current = line_end + 1;

        if (*current == '\n')
        {
            current++;
        }
    }

    printf("--- END OF HEADERS ---\n");

    fflush(stdout);
    return host_found;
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

    printf("NEXUS: Winsock initialized!\n");

    // Step 2: Create TCP socket
    SOCKET server_socket = socket(
        AF_INET,
        SOCK_STREAM,
        IPPROTO_TCP);

    if (server_socket == INVALID_SOCKET)
    {
        printf("Socket creation failed!\n");
        WSACleanup();
        return 1;
    }

    printf("NEXUS: TCP socket created!\n");

    // Step 3: Configure server address
    struct sockaddr_in server_addr;

    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Step 4: Bind socket
    if (bind(
            server_socket,
            (struct sockaddr *)&server_addr,
            sizeof(server_addr)) == SOCKET_ERROR)
    {
        printf("Binding failed! Error: %d\n", WSAGetLastError());

        closesocket(server_socket);
        WSACleanup();
        return 1;
    }

    printf("NEXUS: Socket bound to port 8080!\n");

    // Step 5: Start listening
    if (listen(server_socket, SOMAXCONN) == SOCKET_ERROR)
    {
        printf("Listen failed!\n");

        closesocket(server_socket);
        WSACleanup();
        return 1;
    }

    printf("NEXUS: Server listening on http://127.0.0.1:8080\n");

    // Step 6: Accept multiple sequential clients
    while (1)
    {
        SOCKET client_socket = accept(server_socket, NULL, NULL);

        if (client_socket == INVALID_SOCKET)
        {
            printf("Accept failed!\n");
            continue;
        }

        printf("\nNEXUS: Client connected!\n");

        // Step 7: Receive HTTP request
        // Step 7: Receive complete HTTP headers
        char buffer[4096];

        int total_received = 0;
        int headers_complete = 0;

        while (total_received < (int)sizeof(buffer) - 1)
        {
            int bytes_received = recv(
                client_socket,
                buffer + total_received,
                sizeof(buffer) - 1 - total_received,
                0);

            if (bytes_received == SOCKET_ERROR)
            {
                printf("Request reception failed! Error: %d\n",
                       WSAGetLastError());
                break;
            }

            if (bytes_received == 0)
            {
                printf("Client disconnected!\n");
                break;
            }

            total_received += bytes_received;
            buffer[total_received] = '\0';

            if (strstr(buffer, "\r\n\r\n") != NULL)
            {
                headers_complete = 1;
                break;
            }
        }

        if (!headers_complete)
        {
            printf("Incomplete or oversized HTTP headers!\n");
            closesocket(client_socket);
            continue;
        }

        printf("\n--- NEXUS RECEIVED REQUEST ---\n%s\n", buffer);

        // Step 8: Extract HTTP request line
        char *line_end = strstr(buffer, "\r\n");

        int line_ending_length = 2;

        if (line_end == NULL)
        {
            line_end = strchr(buffer, '\n');
            line_ending_length = 1;
        }

        char request_line[512] = {0};

        if (line_end != NULL)
        {
            int line_length = (int)(line_end - buffer);

            if (line_length >= (int)sizeof(request_line))
            {
                line_length = sizeof(request_line) - 1;
            }

            memcpy(request_line, buffer, line_length);

            request_line[line_length] = '\0';
        }

        // Step 9: Extract HTTP headers
        char *header_start = NULL;
        int host_found = 0;

        if (line_end != NULL)
        {
            header_start = line_end + line_ending_length;

            printf("\nNEXUS: HTTP headers extracted!\n");

            host_found = parse_headers(header_start);
        }

        // Step 10: Parse request line
        char method[16] = {0};
        char path[256] = {0};
        char version[16] = {0};
        char extra;

        int parsed = sscanf(
            request_line,
            "%15s %255s %15s %c",
            method,
            path,
            version,
            &extra);

        printf("\n--- NEXUS REQUEST PARSER ---\n");

        const char *body = "400 Bad Request!";
        const char *status = "400 Bad Request";
        const char *extra_header = "";

        if (parsed != 3)
        {
            printf("Invalid HTTP request line!\n");
        }
        else
        {
            printf("Method: %s\n", method);
            printf("Path: %s\n", path);
            printf("Version: %s\n", version);

            // Step 11: Validate HTTP version
            if (strcmp(version, "HTTP/1.1") != 0 &&
                strcmp(version, "HTTP/1.0") != 0)
            {
                status = "400 Bad Request";
                body = "Unsupported HTTP Version!";
            }

            // Step 12: Handle HTTP methods
            else if (strcmp(version, "HTTP/1.1") == 0 && !host_found)
            {
                status = "400 Bad Request";
                body = "Missing or empty Host header!";
            }

            // Step 13: URL routing
            else if (strcmp(path, "/") == 0)
            {
                status = "200 OK";
                body = "Hello from NEXUS!";
            }
            else if (strcmp(path, "/about") == 0)
            {
                status = "200 OK";
                body = "Welcome to NEXUS HTTP Server!";
            }
            else if (strcmp(path, "/health") == 0)
            {
                status = "200 OK";
                body = "NEXUS is running!";
            }
            else
            {
                status = "404 Not Found";
                body = "404 Not Found!";
            }
        }

        // Step 14: Construct HTTP response
        char response[1024];

        int body_length = (int)strlen(body);

        int header_length = snprintf(
            response,
            sizeof(response),
            "HTTP/1.1 %s\r\n"
            "%s"
            "Content-Type: text/plain\r\n"
            "Content-Length: %d\r\n"
            "Connection: close\r\n"
            "\r\n",
            status,
            extra_header,
            body_length);

        if (header_length < 0 ||
            header_length + body_length > (int)sizeof(response))
        {
            printf("Response construction failed!\n");
        }
        else
        {
            // Step 15: Append response body
            memcpy(
                response + header_length,
                body,
                body_length);

            int response_length = header_length + body_length;

            // Step 16: Send complete response
            if (send_all(
                    client_socket,
                    response,
                    response_length) == -1)
            {
                printf("Response transmission failed!\n");
            }
            else
            {
                printf("NEXUS: Complete HTTP response sent!\n");
            }
        }

        // Step 17: Close client connection
        closesocket(client_socket);

        printf("NEXUS: Client connection closed.\n");

        fflush(stdout);
    }

    // Cleanup
    closesocket(server_socket);
    WSACleanup();

    return 0;
}