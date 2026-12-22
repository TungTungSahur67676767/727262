// UDP-сервер: получает сообщения от клиентов и отправляет их обратно.

#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <winsock2.h>  // Сокеты Windows.
#include <iostream>    // Вывод в консоль.

#pragma comment(lib, "Ws2_32.lib")  // Подключение библиотеки Winsock.

using namespace std;

#define PORT 666

int main() {
    // Буфер для принятого сообщения.
    char buff[1024];

    cout << "UDP DEMO ECHO-SERVER\n";

    // Запуск Winsock версии 2.2.
    WSADATA ws{};
    int err = WSAStartup(0x0202, &ws);

    if (err != 0) {
        cout << "WSAStartup: " << err << endl;
        return 1;
    }

    // Создание UDP-сокета IPv4.
    SOCKET Lsock = socket(AF_INET, SOCK_DGRAM, 0);

    if (Lsock == INVALID_SOCKET) {
        cout << "socket: " << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    // Настройка адреса сервера.
    sockaddr_in Laddr{};
    Laddr.sin_family = AF_INET;
    Laddr.sin_addr.s_addr = INADDR_ANY;  // Принимать сообщения на всех локальных адресах.
    Laddr.sin_port = htons(PORT);

    // Привязка сокета к адресу и порту.
    if (bind(Lsock, (sockaddr*)&Laddr, sizeof(Laddr)) == SOCKET_ERROR) {
        cout << "bind: " << WSAGetLastError() << endl;
        closesocket(Lsock);
        WSACleanup();
        return 1;
    }

    cout << "UDP server: port " << PORT << ". Start the client.\n" << flush;

    // Сервер постоянно ждёт новые сообщения от клиентов.
    while (1) {
        // Здесь будет храниться адрес отправителя.
        sockaddr_in Caddr{};
        int Caddr_size = sizeof(Caddr);

        // Получаем сообщение и адрес клиента.
        int bsize = recvfrom(Lsock, buff, sizeof(buff) - 1, 0,
                             (sockaddr*)&Caddr, &Caddr_size);

        if (bsize == SOCKET_ERROR) {
            err = WSAGetLastError();
            cout << "recvfrom: " << err << endl;

            // Если датаграмма слишком большая, пропускаем её.
            if (err == WSAEMSGSIZE) {
                err = 0;
                continue;
            }

            break;
        }

        // Пытаемся определить имя компьютера отправителя.
        HOSTENT* hst = gethostbyaddr((char*)&Caddr.sin_addr,
                                     sizeof(Caddr.sin_addr), AF_INET);

        cout << "NEW DATAGRAM!\n"
             << (hst ? hst->h_name : "Unknown host") << '\n';

        // Выводим IP-адрес и порт клиента.
        cout << inet_ntoa(Caddr.sin_addr) << ':'
             << ntohs(Caddr.sin_port) << '\n';

        // Добавляем нулевой символ для вывода сообщения как строки.
        buff[bsize] = '\0';
        cout << "C=>S: " << buff << endl;

        // Отправляем клиенту полученные байты обратно.
        if (sendto(Lsock, buff, bsize, 0,
                   (sockaddr*)&Caddr, sizeof(Caddr)) == SOCKET_ERROR) {
            err = WSAGetLastError();
            cout << "sendto: " << err << endl;
            break;
        }
    }

    // Закрываем сокет и завершаем работу Winsock.
    closesocket(Lsock);
    WSACleanup();

    return err != 0;
}
