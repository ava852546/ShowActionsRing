#include "../src/Json.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>

int main() {
    auto response = json::parse(R"({"id":1,"result":{"result":{"value":{"ok":true,"code":"SUCCESS"}}}})");
    assert(response["id"].text == "1");
    assert(response["result"]["result"]["value"]["ok"].type == json::Value::Type::Boolean);
    assert(response["result"]["result"]["value"]["code"].text == "SUCCESS");
    assert(response["missing"].type == json::Value::Type::Null);
    auto targets = json::parse(R"([{"title":"Unrelated"},{"title":"Logi Options+","url":"file:\/\/\/C:\/Program%20Files\/LogiOptionsPlus\/resources\/app.asar\/index.html"}])");
    assert(targets.items.size() == 2);
    assert(targets.items[1]["url"].text.find("/LogiOptionsPlus/resources/app.asar/index.html") != std::string::npos);
    assert(json::parse("\"\\u5708\\ud83d\\ude00\"").text == "\xe5\x9c\x88\xf0\x9f\x98\x80");
    std::string escaped = "quotes \" \\ \n\t\r";
    escaped += '\0';
    assert(json::parse(json::quote(escaped)).text == escaped);
    for (const char* invalid : {"", "{", "[]garbage", "{\"id\":1,\"id\":2}", "[1,]", "01", "-", "1e", "\"\\ud800\"", "\"\\udc00\"", "\"\\q\"", "truefalse", "{\"a\" 1}"}) {
        bool rejected = false;
        try { json::parse(invalid); } catch (const std::exception&) { rejected = true; }
        assert(rejected);
    }
    bool deepRejected = false;
    try { json::parse(std::string(34, '[') + "0" + std::string(34, ']')); } catch (const std::exception&) { deepRejected = true; }
    assert(deepRejected);
    std::cout << "JSON response parsing tests passed.\n";
}
