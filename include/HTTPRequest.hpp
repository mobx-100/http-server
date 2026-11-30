#pragma once
#include <string>
#include <map>
#include <vector>
using namespace std;
struct HTTPRequest {
    string method;
    string path;
    string version;
    map<string,vector<string>> headers;
    string body;
};

