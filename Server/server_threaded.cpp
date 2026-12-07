#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstdio>
#include <thread>
#include <vector>

#pragma comment(lib, "Ws2_32.lib")

#define DEFAULT_BUFLEN 512
#define DEFAULT_PORT "27015"

// Один вызов функции — одно клиентское подключение.
void ClientConnection(SOCKET clientSocket)
{
    char buffer[DEFAULT_BUFLEN];

    while (true)
    {
        int received = recv(clientSocket, buffer, sizeof(buffer), 0);
        if (received == 0)
        {
            printf("Client disconnected\n");
            break;
        }
        if (received == SOCKET_ERROR)
        {
            printf("recv failed: %d\n", WSAGetLastError());
            break;
        }

        printf("Received %d bytes\n", received);

        // TCP send может отправить только часть буфера.
        int totalSent = 0;
        while (totalSent < received)
        {
            int sent = send(clientSocket, buffer + totalSent,
                            received - totalSent, 0);
            if (sent == SOCKET_ERROR || sent == 0)
            {
                printf("send failed: %d\n", sent == SOCKET_ERROR ? WSAGetLastError() : 0);
                closesocket(clientSocket);
                return;
            }
            totalSent += sent;
        }
        printf("Sent %d bytes\n", totalSent);
    }

    closesocket(clientSocket);
}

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

    std::vector<std::thread> workers;

    while (true)
    {
        // Ожидаем нового подключения.
        SOCKET clientSocket = accept(listenSocket, nullptr, nullptr);
        if (clientSocket == INVALID_SOCKET)
        {
            printf("accept failed: %d\n", WSAGetLastError());
            break;
        }

        printf("New client connected\n");

        // Создаём поток и добавляем его в вектор с потоками.
        workers.emplace_back(ClientConnection, clientSocket);
    }

    // Закрываем сокет прослушивания.
    closesocket(listenSocket);

    // Дожидаемся завершения работы всех потоков.
    for (std::thread& worker : workers)
    {
        if (worker.joinable())
            worker.join();
    }

    WSACleanup();

    return 0;
}