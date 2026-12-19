#include <stdio.h>
#include <winsock2.h>
#include <string.h>
#include <limits.h>
#include <ctype.h>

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
void trim_right(char *text, int length)
{

    while (length > 0 &&
           (text[length - 1] == ' ' ||
            text[length - 1] == '\t'))
    {
        text[length - 1] = '\0';
        length--;
    }
}
// Validates HTTP header values.
int is_valid_header_value(const char *value)
{
    for (int i = 0; value[i] != '\0'; i++)
    {
        unsigned char ch = (unsigned char)value[i];

        if ((ch < 32 && ch != '\t') || ch == 127)
        {
            return 0;
        }
    }

    return 1;
}
// Validates HTTP header names.
int is_valid_header_name(const char *name)
{
    if (*name == '\0')
    {
        return 0;
    }

    for (int i = 0; name[i] != '\0'; i++)
    {
        char ch = name[i];

        if (!((ch >= 'A' && ch <= 'Z') ||
              (ch >= 'a' && ch <= 'z') ||
              (ch >= '0' && ch <= '9') ||
              strchr("!#$%&'*+-.^_`|~", ch) != NULL))
        {
            return 0;
        }
    }

    return 1;
}

// Parses individual HTTP headers.
// Parses individual HTTP headers.
int parse_headers(
    char *header_start,
    int request_headers_length,
    int *content_length,
    int *content_length_found,
    int *headers_valid)
{
    printf("\n--- NEXUS HEADER PARSER ---\n");

    char *current = header_start;
    char *headers_end = header_start + request_headers_length;

    int host_found = 0;
    int host_count = 0;
    *headers_valid = 1;

    *content_length = 0;
    *content_length_found = 0;

    // Reject embedded null bytes in HTTP headers.
    for (int i = 0; i < request_headers_length; i++)
    {
        if (header_start[i] == '\0')
        {
            printf("Null byte detected in HTTP headers!\n");
            *headers_valid = 0;
            return 0;
        }
    }
    header_start[request_headers_length] = '\0';

    while (current < headers_end)
    {
        char *line_end = NULL;

        for (char *p = current; p < headers_end; p++)
        {
            if (*p == '\n')
            {
                line_end = p;
                break;
            }
        }
        if (line_end == NULL)
        {
            printf("Missing CRLF in HTTP header!\n");
            *headers_valid = 0;
            return 0;
        }

        if (line_end == current || *(line_end - 1) != '\r')
        {
            printf("Invalid HTTP line ending!\n");
            *headers_valid = 0;
            return 0;
        }

        *(line_end - 1) = '\0';
        // Empty line means headers have ended.
        if (*current == '\0')
        {
            break;
        }

        char *colon = NULL;

        for (char *p = current; p < headers_end && *p != '\0'; p++)
        {
            if (*p == ':')
            {
                colon = p;
                break;
            }
        }

        if (colon != NULL)
        {
            *colon = '\0';

            char *name = current;

            char *value = trim_left(colon + 1);

            int value_length = (int)((line_end - 1) - value);

            trim_right(value, value_length);

            if (!is_valid_header_name(name))
            {
                printf("Invalid HTTP header name!\n");
                *headers_valid = 0;
            }
            if (!is_valid_header_value(value))
            {
                printf("Invalid HTTP header value!\n");
                *headers_valid = 0;
            }

            printf("Header Name: %s\n", name);
            printf("Header Value: %s\n", value);

            // Host header
            if (_stricmp(name, "Host") == 0)
            {
                host_count++;

                if (host_count > 1)
                {
                    printf("Duplicate Host header!\n");
                    *headers_valid = 0;
                }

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
            // Transfer-Encoding header
            else if (_stricmp(name, "Transfer-Encoding") == 0)
            {
                printf("Unsupported Transfer-Encoding header!\n");
                *headers_valid = 0;
            }

            // Content-Length header
            else if (_stricmp(name, "Content-Length") == 0)
            {
                if (*content_length_found != 0)
                {
                    printf("Duplicate Content-Length header!\n");
                    *content_length_found = -1;
                }
                else
                {
                    int parsed_length = 0;
                    int valid = 1;

                    if (*value == '\0')
                    {
                        valid = 0;
                    }

                    int value_length = (int)strlen(value);

                    for (int i = 0; i < value_length; i++)
                    {
                        if (value[i] < '0' || value[i] > '9')
                        {
                            valid = 0;
                            break;
                        }

                        int digit = value[i] - '0';

                        if (parsed_length > (INT_MAX - digit) / 10)
                        {
                            valid = 0;
                            break;
                        }

                        parsed_length = parsed_length * 10 + digit;
                    }

                    if (valid)
                    {
                        *content_length = parsed_length;
                        *content_length_found = 1;

                        printf(
                            "NEXUS Content-Length: %d\n",
                            *content_length);
                    }
                    else
                    {
                        printf("Invalid Content-Length!\n");
                        *content_length_found = -1;
                    }
                }
            }
        }
        else
        {
            printf("Invalid header line: %s\n", current);
            *headers_valid = 0;
        }

        if (line_end == NULL)
        {
            break;
        }

        current = line_end + 1;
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

        // Step 7: Receive HTTP headers
        char buffer[4096];

        int total_received = 0;
        int headers_complete = 0;
        int header_bytes = 0;

        while (total_received < (int)sizeof(buffer) - 1)
        {
            int bytes_received = recv(
                client_socket,
                buffer + total_received,
                sizeof(buffer) - 1 - total_received,
                0);

            if (bytes_received == SOCKET_ERROR)
            {
                printf("Request reception failed!\n");
                break;
            }

            if (bytes_received == 0)
            {
                printf("Client disconnected!\n");
                break;
            }

            total_received += bytes_received;
            buffer[total_received] = '\0';

            char *header_end = NULL;

            for (int i = 0; i <= total_received - 4; i++)
            {
                if (buffer[i] == '\r' &&
                    buffer[i + 1] == '\n' &&
                    buffer[i + 2] == '\r' &&
                    buffer[i + 3] == '\n')
                {
                    header_end = buffer + i;
                    break;
                }
            }

            if (header_end != NULL)
            {
                headers_complete = 1;

                header_bytes = (int)(header_end - buffer) + 4;

                printf("NEXUS: Headers received: %d bytes\n",
                       header_bytes);

                break;
            }
        }

        if (!headers_complete)
        {
            printf("Incomplete or oversized HTTP headers!\n");
            closesocket(client_socket);
            continue;
        }

        // Step 8: Extract HTTP request line

        char *line_end = NULL;

        for (int i = 0; i < header_bytes - 1; i++)
        {
            if (buffer[i] == '\r' && buffer[i + 1] == '\n')
            {
                line_end = buffer + i;
                break;
            }
        }

        char request_line[512] = {0};

        if (line_end == NULL ||
            (line_end - buffer) >= (int)sizeof(request_line))
        {
            printf("Invalid request line!\n");
            closesocket(client_socket);
            continue;
        }

        int line_length = (int)(line_end - buffer);
        int request_line_valid = 1;

        for (int i = 0; i < line_length; i++)
        {
            if (buffer[i] == '\0')
            {
                request_line_valid = 0;
                break;
            }
        }

        if (!request_line_valid)
        {
            printf("Null byte detected in HTTP request line!\n");
            closesocket(client_socket);
            continue;
        }
        memcpy(request_line, buffer, line_length);

        request_line[line_length] = '\0';

        // Step 9: Parse HTTP headers

        char *header_start = line_end + 2;
        int request_headers_length =
            (int)((buffer + header_bytes - 2) - header_start);

        int host_found = 0;
        int content_length = 0;
        int content_length_found = 0;
        int headers_valid = 1;

        host_found = parse_headers(
            header_start,
            request_headers_length,
            &content_length,
            &content_length_found,
            &headers_valid);
        if (content_length_found < 0)
        {
            headers_valid = 0;
        }

        // Reject malformed headers.
        if (!headers_valid)
        {
            printf("Malformed HTTP headers!\n");
            closesocket(client_socket);
            continue;
        }

        // Step 10: Calculate expected request size

        if (content_length > (int)sizeof(buffer) - 1 - header_bytes)
        {
            printf("Request body exceeds buffer capacity!\n");
            closesocket(client_socket);
            continue;
        }

        int expected_total = header_bytes + content_length;

        if (total_received > expected_total)
        {
            printf("Unexpected extra request data!\n");
            closesocket(client_socket);
            continue;
        }

        printf("NEXUS: Expected total bytes: %d\n",
               expected_total);

        // Step 11: Receive remaining request body

        int body_complete = 1;

        while (total_received < expected_total)
        {
            int bytes_received = recv(
                client_socket,
                buffer + total_received,
                expected_total - total_received,
                0);

            if (bytes_received == SOCKET_ERROR || bytes_received == 0)
            {
                printf("Incomplete request body!\n");
                body_complete = 0;
                break;
            }

            total_received += bytes_received;
        }

        if (!body_complete)
        {
            closesocket(client_socket);
            continue;
        }

        buffer[total_received] = '\0';

        printf("\n--- NEXUS COMPLETE REQUEST RECEIVED ---\n");
        printf("Total bytes: %d\n", total_received);

        printf("Request body: %s\n",
               buffer + header_bytes);

        // Step 10: Parse request line
        char method[16] = {0};
        char path[256] = {0};
        char version[16] = {0};
        char extra;

        int parsed;
        int request_line_length = (int)strlen(request_line);
        int space_count = 0;
        int invalid_separator = 0;

        for (int i = 0; i < request_line_length; i++)
        {
            if (request_line[i] == ' ')
            {
                space_count++;
            }
            else if (isspace((unsigned char)request_line[i]))
            {
                invalid_separator = 1;
            }
            else if ((unsigned char)request_line[i] < 0x20 ||
                     (unsigned char)request_line[i] > 0x7E)
            {
                invalid_separator = 1;
            }
        }

        if (request_line_length == 0 ||
            request_line[0] == ' ' ||
            request_line[0] == '\t' ||
            request_line[request_line_length - 1] == ' ' ||
            request_line[request_line_length - 1] == '\t' ||
            space_count != 2 ||
            invalid_separator)
        {
            printf("Invalid whitespace in request line!\n");
            parsed = 0;
        }
        else
        {
            parsed = sscanf(
                request_line,
                "%15s %255s %15s %c",
                method,
                path,
                version,
                &extra);
        }

        printf("\n--- NEXUS REQUEST PARSER ---\n");

        const char *body = "400 Bad Request!";
        const char *status = "400 Bad Request";
        const char *extra_header = "";
        char post_response[512] = {0};

        if (parsed != 3)
        {
            printf("Invalid HTTP request line!\n");
        }
        else
        {
            printf("Method: %s\n", method);
            printf("Path: %s\n", path);
            printf("Version: %s\n", version);

            // Step 11: Validate HTTP method
            if (strcmp(method, "GET") != 0 &&
                strcmp(method, "POST") != 0)
            {
                status = "405 Method Not Allowed";
                body = "HTTP method not supported!";
                extra_header = "Allow: GET, POST\r\n";
            }

            // Step 12: Validate HTTP version
            else if (strcmp(version, "HTTP/1.1") != 0 &&
                     strcmp(version, "HTTP/1.0") != 0)
            {
                status = "400 Bad Request";
                body = "Unsupported HTTP Version!";
            }
            // Step 13: Validate request path
            else if (path[0] != '/')
            {
                status = "400 Bad Request";
                body = "Invalid request path!";
            }

            // Step 14: validate host header
            else if (strcmp(version, "HTTP/1.1") == 0 && !host_found)
            {
                status = "400 Bad Request";
                body = "Missing or empty Host header!";
            }
            else if (strcmp(method, "POST") == 0)
            {
                if (strcmp(path, "/data") == 0)
                {
                    int received_body_length = total_received - header_bytes;

                    if (received_body_length > 400)
                    {
                        status = "413 Content Too Large";
                        body = "POST body exceeds the supported limit!";
                    }
                    else
                    {
                        status = "200 OK";

                        snprintf(
                            post_response,
                            sizeof(post_response),
                            "NEXUS received: %.*s",
                            received_body_length,
                            buffer + header_bytes);

                        body = post_response;
                    }
                }
                else
                {
                    status = "404 Not Found";
                    body = "POST route not found!";
                }
            }
            // Step 15: URL routing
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
