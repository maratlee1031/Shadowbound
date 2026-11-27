#pragma once

#include <string>
#include <utility>

namespace sd {

// A playable character ("characters" in the data): who it is, for the select screen (name, title,
// a short bio, the model it wears), and how it fights: the id of a FightingStyle in the library.
// The style holds the whole moveset (stance, walk, button table), so two characters can share one
// style and differ only in looks.
class CharacterData {
public:
    CharacterData(std::string id, std::string name, std::string styleId, std::string title = {},
                  std::string bio = {}, std::string model = {})
        : id_(std::move(id)),
          name_(std::move(name)),
          styleId_(std::move(styleId)),
          title_(std::move(title)),
          bio_(std::move(bio)),
          model_(std::move(model)) {}

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& styleId() const { return styleId_; }
    const std::string& title() const { return title_; }   // 稱號, e.g. "街頭老大"
    const std::string& bio() const { return bio_; }
    const std::string& model() const { return model_; }   // a model file; empty: not chosen yet

private:
    std::string id_;
    std::string name_;
    std::string styleId_;
    std::string title_;
    std::string bio_;
    std::string model_;
};

}  // namespace sd
