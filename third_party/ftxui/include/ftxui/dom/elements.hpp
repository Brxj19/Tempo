#pragma once

#include <initializer_list>
#include <sstream>
#include <string>
#include <vector>

namespace ftxui {

class Element {
public:
    Element() = default;
    explicit Element(std::string text) : text_(std::move(text)) {}

    [[nodiscard]] const std::string& str() const {
        return text_;
    }

private:
    std::string text_;
};

inline Element text(std::string value) {
    return Element(std::move(value));
}

inline Element vbox(std::initializer_list<Element> children) {
    std::ostringstream stream;
    bool first = true;
    for (const Element& child : children) {
        if (!first) {
            stream << '\n';
        }
        first = false;
        stream << child.str();
    }
    return Element(stream.str());
}

inline Element vbox(const std::vector<Element>& children) {
    std::ostringstream stream;
    for (std::size_t index = 0; index < children.size(); ++index) {
        if (index != 0U) {
            stream << '\n';
        }
        stream << children[index].str();
    }
    return Element(stream.str());
}

inline std::string render(const Element& element) {
    return element.str();
}

}  // namespace ftxui
