#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstdio>

#pragma comment(lib, "Ws2_32.lib")

#define DEFAULT_BUFLEN 512
#define DEFAULT_PORT "27015"

int main()
{
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0)
    {
        printf("WSAStartup failed: %d\n", result);
        return 1;
    }

    // Настройка адреса сервера. Описываем какой адрес нужен серверу.
    addrinfo hints = {};
    hints.ai_family = AF_INET;          // Используем IPv4.
    hints.ai_socktype = SOCK_STREAM;    // Используем потоковые сокеты.
    hints.ai_protocol = IPPROTO_TCP;    // Используем протокол TCP.
    hints.ai_flags = AI_PASSIVE;        // Используем адрес для ожидания входящих подключений.

    // Получаем подходящие параметры адреса.
    addrinfo* address = nullptr;
    result = getaddrinfo(nullptr, DEFAULT_PORT, &hints, &address);
    if (result != 0)
    {
        printf("getaddrinfo failed: %d\n", result);
        WSACleanup();
        return 1;
    }

    // Создаём сокет.
    SOCKET listenSocket = socket(address->ai_family,
                                 address->ai_socktype,
                                 address->ai_protocol);
    if (listenSocket == INVALID_SOCKET)
    {
        printf("socket failed: %d\n", WSAGetLastError());
        freeaddrinfo(address);
        WSACleanup();
        return 1;
    }

    // Привязываем сокет к локальному адресу и порту.
    result = bind(listenSocket, address->ai_addr, (int)address->ai_addrlen);
    freeaddrinfo(address);
    if (result == SOCKET_ERROR)
    {
        printf("bind failed: %d\n", WSAGetLastError());
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    // Переводим сокет в состояние прослушивания.
    if (listen(listenSocket, SOMAXCONN) == SOCKET_ERROR)
    {
        printf("listen failed: %d\n", WSAGetLastError());
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    printf("Server listening on port %s\n", DEFAULT_PORT);

    // fd_set - структура, в которой хранится мн-во сокетов, за которыми мы хотим наблюдать.
    fd_set master;
    FD_ZERO(&master);
    FD_SET(listenSocket, &master);

    while (true)
    {
        // После выполнения select оставляет внутри только активные сокеты. Остальные теряются, поэтому копируем master.
        fd_set readSet = master;
        int ready = select(0, &readSet, nullptr, nullptr, nullptr);
        if (ready == SOCKET_ERROR)
        {
            printf("select failed: %d\n", WSAGetLastError());
            break;
        }

        for (u_int i = 0; i < readSet.fd_count; ++i)
        {
            SOCKET s = readSet.fd_array[i];

            if (s == listenSocket)
            {
                SOCKET client = accept(listenSocket, nullptr, nullptr);
                if (client == INVALID_SOCKET)
                {
                    printf("accept failed: %d\n", WSAGetLastError());
                    continue;
                }

                if (master.fd_count >= FD_SETSIZE)
                {
                    printf("Too many clients\n");
                    closesocket(client);
                    continue;
                }

                FD_SET(client, &master);
                printf("New client connected\n");
            }
            else
            {
                char buffer[DEFAULT_BUFLEN];
                int received = recv(s, buffer, sizeof(buffer), 0);

                bool disconnect = (received <= 0);

                if (received == SOCKET_ERROR)
                    printf("recv failed: %d\n", WSAGetLastError());

                if (received > 0)
                {
                    printf("Received %d bytes\n", received);
                    int totalSent = 0;
                    while (totalSent < received)
                    {
                        int sent = send(s, buffer + totalSent, received - totalSent, 0);
                        if (sent <= 0)
                        {
                            if (sent == SOCKET_ERROR)
                                printf("send failed: %d\n", WSAGetLastError());
                            disconnect = true;
                            break;
                        }
                        totalSent += sent;
                    }
                }

                if (disconnect)
                {
                    FD_CLR(s, &master);
                    closesocket(s);
                    printf("Client disconnected\n");
                }
            }
        }
    }

    for (u_int i = 0; i < master.fd_count; ++i)
        closesocket(master.fd_array[i]);

    WSACleanup();

    return 0;
}