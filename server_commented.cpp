#include "chat.h"       // Общие настройки и функции обмена пакетами.
#include <windows.h>    // Нужна для настройки консоли и типов Windows.
#include <iostream>     // Ввод и вывод текста.
#include <map>          // Контейнер для хранения пользователей.
#include <mutex>        // Защита общих данных от одновременного изменения.
#include <thread>       // Отдельный поток для каждого клиента.

using namespace std;

// Здесь хранятся все участники чата:
// ключ — ник пользователя, значение — его сокет.
map<string, SOCKET> clients;

// Этот объект не даёт нескольким потокам одновременно менять список клиентов.
mutex chatMutex;

// Отправляет сообщение одному конкретному клиенту.
void deliver(SOCKET s, Packet type, const string& text) {
    // Если отправить сообщение не удалось, начинаем завершать соединение.
    if (!sendPacket(s, type, text)) shutdown(s, SD_BOTH);
}

// Отправляет сообщение всем клиентам, кроме клиента except.
// По умолчанию except не задан, поэтому сообщение получают все.
void broadcast(Packet type, const string& text, SOCKET except = INVALID_SOCKET) {
    // Проходим по всем пользователям в таблице clients.
    for (const auto& client : clients) {
        // client.second — это сокет пользователя.
        // Если это не исключённый клиент, отправляем ему сообщение.
        if (client.second != except) deliver(client.second, type, text);
    }
}

// Проверяет ник и добавляет нового пользователя в чат.
bool joinChat(SOCKET s, const string& nick) {
    // Ник не должен быть пустым, длиннее 32 байт или содержать пробелы и переносы строк.
    if (nick.empty() || nick.size() > 32 || nick.find_first_of(" \t\r\n") != string::npos) {
        sendPacket(s, Notice, "Ник должен занимать от 1 до 32 байт, без пробелов.");
        return false; // Не разрешаем вход.
    }

    // Закрываем доступ к общей таблице, пока проверяем и добавляем пользователя.
    lock_guard<mutex> lock(chatMutex);

    // Проверяем, есть ли уже пользователь с таким ником.
    if (clients.count(nick)) {
        sendPacket(s, Notice, "Этот ник уже занят.");
        return false;
    }

    // Отправляем клиенту подтверждение, что он может войти.
    if (!sendPacket(s, Nick, "Вы вошли в чат.")) return false;

    clients[nick] = s; // Добавляем в таблицу ник и сокет нового пользователя.

    string notice = nick + " входит в чат."; // Создаём сообщение о входе.
    broadcast(Notice, notice, s);            // Сообщаем всем, кроме самого нового клиента.
    cout << notice << endl;                  // Показываем событие в консоли сервера.

    return true; // Пользователь успешно вошёл.
}

// Обслуживает одного клиента: принимает его сообщения и отправляет ответы.
void handleClient(SOCKET s) {
    Packet type;  // Тип полученного пакета.
    string nick, text; // nick — ник клиента, text — текст сообщения.

    // Сначала клиент обязан прислать пакет с ником.
    // Проверяем, что пакет получен, его тип Nick и вход разрешён.
    if (!receivePacket(s, type, nick) || type != Nick || !joinChat(s, nick)) {
        closesocket(s); // Если проверка не пройдена, закрываем соединение.
        return;
    }

    // Постоянно принимаем сообщения от этого клиента.
    while (receivePacket(s, type, text)) {
        if (text.size() > MAX_INPUT) break; // Слишком длинное сообщение не обрабатываем.

        // Защищаем список клиентов, пока обрабатываем сообщение и обращаемся к нему.
        lock_guard<mutex> lock(chatMutex);

        // Если тип Public, это сообщение для общего чата.
        if (type == Public) {
            broadcast(Public, nick + ": " + text); // Добавляем ник и рассылаем всем.
        }
        // Если тип Private, это личное сообщение.
        else if (type == Private) {
            // В начале текста находится ник получателя, после первого пробела — само сообщение.
            size_t space = text.find(' '); // Ищем первый пробел.

            // Проверяем, что ник и текст сообщения присутствуют.
            if (space == string::npos || space == 0 || space + 1 == text.size()) {
                deliver(s, Notice, "Формат: /w ник текст");
                continue; // Переходим к следующему сообщению этого клиента.
            }

            string recipient = text.substr(0, space); // Получаем ник адресата.

            auto it = clients.find(recipient); // Ищем адресата в списке клиентов.

            if (it == clients.end()) {
                // Если такого пользователя нет, сообщаем об этом отправителю.
                deliver(s, Notice, "Участника " + recipient + " нет в чате.");
            } else {
                // it->second — сокет найденного пользователя.
                // Отправляем личное сообщение только ему.
                deliver(it->second, Private,
                        "[Лично] " + nick + ": " + text.substr(space + 1));
            }
        }
        else {
            break; // Если пришёл неподдерживаемый тип, прекращаем обработку клиента.
        }
    }

    // Клиент отключился или произошла ошибка получения данных.
    // Блокируем список, чтобы безопасно удалить пользователя.
    lock_guard<mutex> lock(chatMutex);

    clients.erase(nick); // Удаляем ник и сокет клиента из таблицы.
    closesocket(s);      // Закрываем соединение с этим клиентом.

    string notice = nick + " выходит из чата."; // Создаём сообщение о выходе.
    broadcast(Notice, notice);                  // Сообщаем оставшимся участникам.
    cout << notice << endl;                     // Выводим событие в консоль сервера.
}

// Главная функция сервера. Здесь запускается сервер и принимаются подключения.
int main() {
    SetConsoleOutputCP(CP_UTF8); // Настраиваем вывод русского текста в консоли.

    WSADATA wsa; // Структура для информации о Winsock.

    // Запускаем Winsock версии 2.2.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cerr << "Не удалось запустить WinSock.\n";
        return 1;
    }

    sockaddr_in addr{};          // Структура с адресом сервера.
    addr.sin_family = AF_INET;   // Используем IPv4.
    addr.sin_port = htons(PORT); // Сервер будет работать на порту 12345.

    // INADDR_ANY означает, что сервер принимает подключения на всех своих IPv4-адресах.
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    // Создаём TCP-сокет, который будет принимать новые подключения.
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // Проверяем создание сокета, привязку порта и запуск режима ожидания подключений.
    if (listener == INVALID_SOCKET ||
        bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
        listen(listener, SOMAXCONN) == SOCKET_ERROR) {

        int error = WSAGetLastError(); // Получаем номер ошибки Winsock.
        cerr << "Не удалось открыть порт " << PORT << ". Ошибка WinSock " << error << endl;

        if (listener != INVALID_SOCKET) closesocket(listener); // Закрываем сокет, если он был создан.
        WSACleanup(); // Завершаем работу Winsock.
        return 1;
    }

    cout << "Сервер ждёт клиентов. Порт " << PORT << endl;

    // Бесконечно ждём новых клиентов.
    while (true) {
        SOCKET s = accept(listener, nullptr, nullptr); // Принимаем подключение нового клиента.

        if (s == INVALID_SOCKET) break; // Если подключение принять не удалось, выходим из цикла.

        // Ограничиваем время ожидания отправки данных: 3000 миллисекунд, то есть 3 секунды.
        DWORD timeout = 3000;
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO,
                   reinterpret_cast<const char*>(&timeout), sizeof(timeout));

        // Для нового клиента создаём отдельный поток.
        // detach() отделяет его, чтобы сервер мог сразу принимать следующих клиентов.
        thread(handleClient, s).detach();
    }

    closesocket(listener); // Закрываем сокет, который принимал новые подключения.
    WSACleanup();          // Завершаем работу Winsock.

    return 0; // Сервер завершил работу.
}
