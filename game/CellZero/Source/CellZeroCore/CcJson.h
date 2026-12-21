#pragma once

// Parser JSON minimo para CellZeroCore (sin dependencias de Unreal).

#include <map>
#include <string>
#include <vector>

namespace cc {

struct Json {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool b = false;
    double num = 0.0;
    std::string str;
    std::vector<Json> arr;
    std::map<std::string, Json> obj;

    bool IsNull() const { return type == Type::Null; }
    bool IsBool() const { return type == Type::Bool; }
    bool IsNumber() const { return type == Type::Number; }
    bool IsString() const { return type == Type::String; }
    bool IsArray() const { return type == Type::Array; }
    bool IsObject() const { return type == Type::Object; }

    bool Has(const std::string& key) const {
        return type == Type::Object && obj.find(key) != obj.end();
    }
    const Json* Find(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }
    const Json& At(const std::string& key) const;

    std::string AsString(const std::string& def = "") const { return type == Type::String ? str : def; }
    double AsNumber(double def = 0.0) const { return type == Type::Number ? num : def; }
    int AsInt(int def = 0) const { return type == Type::Number ? static_cast<int>(num) : def; }
    bool AsBool(bool def = false) const { return type == Type::Bool ? b : def; }
    const std::vector<Json>& AsArray() const { return arr; }
};

// Lanza std::runtime_error si el texto no es JSON valido.
Json ParseJson(const std::string& text);

// Lanza std::runtime_error si no se puede abrir/leer.
std::string ReadTextFile(const std::string& path);

} // namespace cc
