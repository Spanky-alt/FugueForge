#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace fugue {

struct JsonError : std::runtime_error { using std::runtime_error::runtime_error; };

// Minimal deterministic JSON value: integers stay integers, object key order is preserved.
class Json {
public:
    enum class Type { Null, Bool, Int, Double, String, Array, Object };
    Json() = default;
    Json(bool v) : type_(Type::Bool), int_(v ? 1 : 0) {}
    Json(int v) : type_(Type::Int), int_(v) {}
    Json(int64_t v) : type_(Type::Int), int_(v) {}
    Json(double v) : type_(Type::Double), dbl_(v) {}
    Json(const char* v) : type_(Type::String), str_(v) {}
    Json(std::string v) : type_(Type::String), str_(std::move(v)) {}
    static Json array() { Json j; j.type_ = Type::Array; return j; }
    static Json object() { Json j; j.type_ = Type::Object; return j; }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }

    void push(Json v) { arr_.push_back(std::move(v)); }
    void set(const std::string& key, Json v);
    const Json* find(const std::string& key) const;

    // Checked accessors; `what` names the field in error messages.
    int64_t asInt(const std::string& what) const;
    double asDouble(const std::string& what) const;
    bool asBool(const std::string& what) const;
    const std::string& asString(const std::string& what) const;
    const std::vector<Json>& asArray(const std::string& what) const;
    void requireObject(const std::string& what) const;

    std::string dump(bool pretty = true) const;
    static Json parse(const std::string& text);

private:
    void write(std::string& out, int indent, bool pretty) const;
    Type type_ = Type::Null;
    int64_t int_ = 0;
    double dbl_ = 0;
    std::string str_;
    std::vector<Json> arr_;
    std::vector<std::pair<std::string, Json>> obj_;
};

} // namespace fugue
