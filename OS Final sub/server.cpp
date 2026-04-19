#include <iostream>
#include <fstream>
#include <sstream>
#include <cstring>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <vector>
#include <utility>
#include <functional>
#include <thread>

using namespace std;

const char adamKey[] = "adamsocketkey";

struct UserRecord {
    string username;
    string passHash;
    string role;
};

vector<UserRecord> userTable;

void flip_bytes(char *buffer, int length) {
    int keyLength = strlen(adamKey);
    for (int i = 0; i < length; i++) {
        buffer[i] ^= adamKey[i % keyLength];
    }
}

string hash_password(const string &password) {
    hash<string> hasher;
    size_t value = hasher(password);
    return to_string(value);
}

bool load_users(const string &filename) {
    ifstream fileIn(filename.c_str());
    if (!fileIn) {
        return false;
    }
    userTable.clear();
    string line;
    while (getline(fileIn, line)) {
        if (line.empty()) {
            continue;
        }
        istringstream iss(line);
        string name;
        string storedHash;
        string role;
        if (!(iss >> name >> storedHash >> role)) {
            continue;
        }
        UserRecord user;
        user.username = name;
        user.passHash = storedHash;
        user.role = role;
        userTable.push_back(user);
    }
    return !userTable.empty();
}

bool authenticate_user(const string &username, const string &password, string &roleOut) {
    string checkHash = hash_password(password);
    for (size_t i = 0; i < userTable.size(); i++) {
        if (userTable[i].username == username && userTable[i].passHash == checkHash) {
            roleOut = userTable[i].role;
            return true;
        }
    }
    return false;
}

bool has_permission(const string &role, const string &action) {
    if (role == "entry") {
        return action == "ls" || action == "read";
    }
    if (role == "medium") {
        return action == "ls" || action == "read" || action == "copy" || action == "edit";
    }
    if (role == "top") {
        return action == "ls" || action == "read" || action == "copy" || action == "edit" ||
               action == "move" || action == "delete" || action == "upload" || action == "download";
    }
    return false;
}

void handle_client(int clientSocket) {
    char receivedUser[256];
    char receivedPass[256];
    memset(receivedUser, 0, sizeof(receivedUser));
    memset(receivedPass, 0, sizeof(receivedPass));

    int readCount = recv(clientSocket, receivedUser, sizeof(receivedUser), 0);
    if (readCount <= 0) {
        close(clientSocket);
        return;
    }
    flip_bytes(receivedUser, readCount);
    receivedUser[readCount] = '\0';

    readCount = recv(clientSocket, receivedPass, sizeof(receivedPass), 0);
    if (readCount <= 0) {
        close(clientSocket);
        return;
    }
    flip_bytes(receivedPass, readCount);
    receivedPass[readCount] = '\0';

    string userStr = string(receivedUser);
    string passStr = string(receivedPass);
    string userRole = "";
    bool loginOk = authenticate_user(userStr, passStr, userRole);

    char loginReply[16];
    memset(loginReply, 0, sizeof(loginReply));
    if (loginOk) {
        strcpy(loginReply, "OK");
    } else {
        strcpy(loginReply, "FAIL");
    }
    int replyLength = strlen(loginReply);
    flip_bytes(loginReply, replyLength);
    send(clientSocket, loginReply, replyLength, 0);

    if (!loginOk) {
        close(clientSocket);
        return;
    }

    char actionBuffer[1024];
    memset(actionBuffer, 0, sizeof(actionBuffer));

    readCount = recv(clientSocket, actionBuffer, sizeof(actionBuffer), 0);
    if (readCount <= 0) {
        close(clientSocket);
        return;
    }
    flip_bytes(actionBuffer, readCount);
    actionBuffer[readCount] = '\0';

    string action = string(actionBuffer);
    cout << "user " << userStr << " role " << userRole << " action " << action << endl;

    string replyText = has_permission(userRole, action) ? "ACCESS GRANTED" : "ACCESS DENIED";
    char replyBuffer[1024];
    memset(replyBuffer, 0, sizeof(replyBuffer));
    strncpy(replyBuffer, replyText.c_str(), sizeof(replyBuffer) - 1);
    int replySize = strlen(replyBuffer);
    flip_bytes(replyBuffer, replySize);
    send(clientSocket, replyBuffer, replySize, 0);

    close(clientSocket);
}

int main() {
    if (!load_users("users.txt")) {
        return 1;
    }

    int listenSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (listenSocket < 0) {
        return 1;
    }

    sockaddr_in serverAddress;
    memset(&serverAddress, 0, sizeof(serverAddress));
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_addr.s_addr = INADDR_ANY;
    serverAddress.sin_port = htons(54000);

    int reuseFlag = 1;
    setsockopt(listenSocket, SOL_SOCKET, SO_REUSEADDR, &reuseFlag, sizeof(reuseFlag));

    if (bind(listenSocket, (sockaddr *)&serverAddress, sizeof(serverAddress)) < 0) {
        close(listenSocket);
        return 1;
    }

    if (listen(listenSocket, 16) < 0) {
        close(listenSocket);
        return 1;
    }

    while (true) {
        sockaddr_in incomingClient;
        socklen_t incomingSize = sizeof(incomingClient);
        int clientSocket = accept(listenSocket, (sockaddr *)&incomingClient, &incomingSize);
        if (clientSocket < 0) {
            continue;
        }
        thread clientThread(handle_client, clientSocket);
        clientThread.detach();
    }
    return 0;
}
