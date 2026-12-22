// TCP-клиент: подключается к серверу, получает его сообщения
// и отправляет ответы, введённые пользователем.

#define _WINSOCK_DEPRECATED_NO_WARNINGS // Разрешаем использовать gethostbyname() без предупреждения.

#include <winsock2.h>   // Функции Windows для работы с сетевыми сокетами.
#include <iostream>     // Ввод и вывод в консоль: cin, cout.
#include <string>       // Тип string для хранения текста.
#include <cstring>      // Функция memcpy() для копирования IP-адреса.

#pragma comment(lib, "Ws2_32.lib") // Подключаем библиотеку Winsock при сборке.

using namespace std;

#define SRV_HOST "localhost" // Имя компьютера, на котором запущен сервер.
#define SRV_PORT 1234        // Порт сервера.
#define CLNT_PORT 1235       // Локальный порт клиента.
#define BUF_SIZE 64          // Размер буфера: до 63 байт текста и '\0'.

int main() {
    // Запускаем Winsock версии 2.2.
    WSADATA ws{};
    int err = WSAStartup(0x0202, &ws);

    if (err != 0) {
        cout << "WSAStartup: " << err << endl;
        return 1;
    }

    // Создаём IPv4-сокет с потоковой передачей данных (TCP).
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);

    if (s == INVALID_SOCKET) {
        cout << "socket: " << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    // clnt_sin — локальный адрес клиента, srv_sin — адрес сервера.
    sockaddr_in clnt_sin{}, srv_sin{};

    clnt_sin.sin_family = AF_INET;        // Используем IPv4.
    clnt_sin.sin_addr.s_addr = 0;         // Система выбирает локальный IP-адрес.
    clnt_sin.sin_port = htons(CLNT_PORT); // Устанавливаем локальный порт клиента.

    // Привязываем клиентский сокет к локальному адресу и порту 1235.
    if (bind(s, (sockaddr*)&clnt_sin, sizeof(clnt_sin)) == SOCKET_ERROR) {
        cout << "bind: " << WSAGetLastError() << endl;
        closesocket(s);
        WSACleanup();
        return 1;
    }

    // Получаем IP-адрес сервера по имени localhost.
    hostent* hp = gethostbyname(SRV_HOST);

    if (hp == nullptr) {
        cout << "gethostbyname: " << WSAGetLastError() << endl;
        closesocket(s);
        WSACleanup();
        return 1;
    }

    srv_sin.sin_port = htons(SRV_PORT); // Указываем порт сервера.
    srv_sin.sin_family = AF_INET;       // Используем IPv4.

    // Копируем найденный IP-адрес в структуру адреса сервера.
    memcpy(&srv_sin.sin_addr, hp->h_addr_list[0], sizeof(srv_sin.sin_addr));

    // Устанавливаем соединение с сервером.
    if (connect(s, (sockaddr*)&srv_sin, sizeof(srv_sin)) == SOCKET_ERROR) {
        cout << "connect: " << WSAGetLastError() << endl;
        closesocket(s);
        WSACleanup();
        return 1;
    }

    cout << "Connected to " << SRV_HOST << ':' << SRV_PORT << endl;

    char buf[BUF_SIZE]{}; // Буфер для сообщений, полученных от сервера.
    string mst;           // Строка для ответа клиента.

    // Сначала клиент получает сообщение сервера, затем отправляет свой ответ.
    do {
        int used = 0, from_len = 0;

        // Читаем сообщение по одному байту до завершающего '\0'.
        do {
            from_len = recv(s, buf + used, 1, 0);

            if (from_len <= 0)
                break;

            ++used;
        } while (buf[used - 1] != '\0' && used < BUF_SIZE);

        if (from_len <= 0) {
            // recv() возвращает 0 при закрытии соединения и SOCKET_ERROR при ошибке.
            cout << "recv: "
                 << (from_len == 0 ? 0 : WSAGetLastError())
                 << " (0 = closed)\n";
            err = 1;
            break;
        }

        // Проверяем, поместилось ли сообщение целиком в буфер.
        if (buf[used - 1] != '\0') {
            cout << "Message too long\n";
            err = 1;
            break;
        }

        cout << "S=>C: " << buf << endl;

        // Просим пользователя ввести ответ, который поместится в буфер.
        do {
            cout << "C=>S: ";

            if (!getline(cin, mst))
                mst = "Bye"; // При завершении ввода отправляем команду выхода.

            if (mst.size() >= BUF_SIZE)
                cout << "Maximum 63 bytes; try again.\n";

        } while (mst.size() >= BUF_SIZE);

        // Размер сообщения + 1 байт для завершающего нулевого символа.
        int msg_size = (int)mst.size() + 1;
        int sent = 0, n = 0;

        // Отправляем всю строку. Если send() отправил только часть,
        // следующий вызов передаст оставшиеся байты.
        while (sent < msg_size) {
            n = send(s, mst.c_str() + sent, msg_size - sent, 0);

            if (n <= 0)
                break;

            sent += n;
        }

        if (sent != msg_size) {
            cout << "send failed\n";
            err = 1;
            break;
        }

    } while (mst != "Bye"); // Повторяем обмен, пока клиент не отправит Bye.

    closesocket(s); // Закрываем клиентский сокет.
    WSACleanup();   // Завершаем работу Winsock и освобождаем его ресурсы.

    return err;
}
