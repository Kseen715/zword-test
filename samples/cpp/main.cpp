#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"

#define KEEP extern "C" __attribute__((noinline))

struct Shape {
    virtual ~Shape() = default;
    virtual double area() const = 0;
    virtual int sides() const = 0;
};

struct Rect final : Shape {
    double w, h;
    Rect(double w, double h) : w(w), h(h) {}
    double area() const override { return w * h; }
    int sides() const override { return 4; }
};

struct Circle final : Shape {
    double r;
    explicit Circle(double r) : r(r) {}
    double area() const override { return 3.14159265358979 * r * r; }
    int sides() const override { return 0; }
};

template <typename T, size_t N>
struct Ring {
    std::array<T, N> slots{};
    size_t head = 0, used = 0;

    bool push(T value) {
        if (used == N) return false;
        slots[(head + used++) % N] = value;
        return true;
    }

    T pop() {
        if (!used) throw std::out_of_range("ring is empty");
        T value = slots[head];
        head = (head + 1) % N;
        used--;
        return value;
    }
};

KEEP double total_area(const Shape* const* shapes, size_t count, int sides) {
    double total = 0;
    for (size_t i = 0; i < count; i++)
        if (shapes[i]->sides() >= sides) total += shapes[i]->area();
    return total;
}

KEEP int ring_push(Ring<int32_t, 8>* ring, int32_t value) {
    return ring->push(value) ? (int)ring->used : -1;
}

KEEP int ring_drain(Ring<int32_t, 8>* ring, int count) {
    int sum = 0;
    try {
        while (count-- > 0) sum += ring->pop();
    } catch (const std::out_of_range& error) {
        std::fprintf(stderr, "ring_drain: %s\n", error.what());
        return -1;
    }
    return sum;
}

KEEP int json_port(const char* text) {
    try {
        auto doc = nlohmann::json::parse(text);
        int port = doc.at("server").at("port").get<int>();
        return port > 0 && port < 65536 ? port : -1;
    } catch (const nlohmann::json::parse_error&) {
        return -2;
    } catch (const std::exception&) {
        return -3;
    }
}

KEEP int top_word(const char* text, char* out, size_t cap) {
    std::map<std::string, int> counts;
    std::string word;
    for (const char* p = text;; p++) {
        if (*p && *p != ' ') {
            word += *p;
            continue;
        }
        if (!word.empty()) counts[word]++;
        word.clear();
        if (!*p) break;
    }
    if (counts.empty()) return 0;

    auto best = std::max_element(
        counts.begin(), counts.end(),
        [](const auto& a, const auto& b) { return a.second < b.second; });
    std::snprintf(out, cap, "%s", best->first.c_str());
    return best->second;
}

KEEP int64_t weighted_sum(const int32_t* items, size_t count, int32_t limit) {
    auto clamp = [limit](int32_t v) { return std::clamp(v, -limit, limit); };
    int64_t sum = 0;
    for (size_t i = 0; i < count; i++)
        sum += static_cast<int64_t>(clamp(items[i])) * (int64_t)(i + 1);
    return sum;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <json> <text> [ints...]\n", argv[0]);
        return 2;
    }

    std::vector<int32_t> items;
    for (int i = 3; i < argc; i++) items.push_back(std::atoi(argv[i]));
    std::vector<std::unique_ptr<Shape>> owned;
    for (int v : items) {
        if (v % 2)
            owned.push_back(std::make_unique<Circle>(v));
        else
            owned.push_back(std::make_unique<Rect>(v, argc));
    }
    std::vector<const Shape*> shapes;
    for (const auto& shape : owned) shapes.push_back(shape.get());

    Ring<int32_t, 8> ring;
    int pushed = 0;
    for (int v : items) pushed = ring_push(&ring, v);
    char word[32] = "";
    int hits = top_word(argv[2], word, sizeof word);

    std::printf("port %d\n", json_port(argv[1]));
    std::printf("word %s %d\n", word, hits);
    std::printf("area %.3f\n",
                total_area(shapes.data(), shapes.size(), argc % 5));
    std::printf("sum %lld\n",
                (long long)weighted_sum(items.data(), items.size(), 50));
    std::printf("ring %d %d\n", pushed, ring_drain(&ring, argc - 2));
    return 0;
}
