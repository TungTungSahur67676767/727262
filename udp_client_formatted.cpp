// UDP-клиент: отправляет сообщение серверу и получает ответ.

#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <winsock2.h>  // Сокеты Windows.
#include <string>      // std::string.
#include <iostream>    // Ввод и вывод в консоль.
#include <cstring>     // memcpy.

#pragma comment(lib, "Ws2_32.lib")  // Подключение библиотеки Winsock.

using namespace std;

#define PORT 666
#define SERVERADDR "127.0.0.1"  // Адрес сервера на этом же компьютере.

int main() {
    // Буфер для получения ответа от сервера.
    char buff[10 * 1014];

    cout << "UDP Demo Client\nType quit to quit\n";

    // Запуск Winsock версии 2.2.
    WSADATA ws{};
    int err = WSAStartup(0x0202, &ws);

    if (err != 0) {
        cout << "WSAStartup: " << err << endl;
        return 1;
    }

    // Создание UDP-сокета IPv4.
    SOCKET my_sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (my_sock == INVALID_SOCKET) {
        cout << "socket: " << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    // Подготовка адреса UDP-сервера.
    sockaddr_in Daddr{};
    Daddr.sin_family = AF_INET;
    Daddr.sin_port = htons(PORT);
    Daddr.sin_addr.s_addr = inet_addr(SERVERADDR);

    // Если адрес не удалось преобразовать, пробуем найти его по имени.
    if (Daddr.sin_addr.s_addr == INADDR_NONE) {
        HOSTENT* hst = gethostbyname(SERVERADDR);

        if (hst == nullptr) {
            cout << "Unknown host: " << WSAGetLastError() << endl;
            closesocket(my_sock);
            WSACleanup();
            return 1;
        }

        memcpy(&Daddr.sin_addr, hst->h_addr_list[0], sizeof(Daddr.sin_addr));
    }

    // Цикл отправки сообщений и получения ответов.
    while (1) {
        cout << "S<=C: ";

        string SS;

        // Читаем сообщение. Команда quit завершает работу клиента.
        if (!getline(cin, SS) || SS == "quit") {
            break;
        }

        // Проверяем, чтобы сообщение помещалось в буфер сервера.
        if (SS.size() > 1023) {
            cout << "Maximum 1023 bytes; try again.\n";
            continue;
        }

        // Отправляем сообщение серверу.
        if (sendto(my_sock, SS.c_str(), (int)SS.size(), 0,
                   (sockaddr*)&Daddr, sizeof(Daddr)) == SOCKET_ERROR) {
            err = WSAGetLastError();
            cout << "sendto: " << err << endl;
            break;
        }

        // Подготавливаем структуру для адреса отправителя ответа.
        sockaddr_in SRaddr{};
        int SRaddr_size = sizeof(SRaddr);

        // Получаем ответ от сервера.
        int n = recvfrom(my_sock, buff, sizeof(buff) - 1, 0,
                         (sockaddr*)&SRaddr, &SRaddr_size);

        if (n == SOCKET_ERROR) {
            err = WSAGetLastError();
            cout << "recvfrom: " << err << endl;
            break;
        }

        // Добавляем нулевой символ, чтобы вывести данные как строку.
        buff[n] = '\0';
        cout << "S=>C: " << buff << endl;
    }

    // Закрываем сокет и завершаем работу Winsock.
    closesocket(my_sock);
    WSACleanup();

    return err != 0;
}
