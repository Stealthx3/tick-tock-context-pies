// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "imagepie.h"
#include "categoryparts.h"

#include <algorithm>
#include <array>
#include <functional>

namespace ticktock::contextpies
{

using namespace detail;

namespace
{
constexpr std::size_t categoryCount = 8;

struct CategoryInfo {
    const char *id;
    const char *label;
    const char *icon;
};

// The file pie's ids, names and icons (filepie.cpp), so a direction means the
// same on every image. PLACEHOLDER names and icons.
constexpr std::array<CategoryInfo, categoryCount> categories{{
    {"open", "Open", "tt-open"},
    {"share", "Share", "tt-share"},
    {"organize", "Organize", "tt-moveto"},
    {"mark", "Mark", "tt-favorite"},
    {"remove", "Remove", "tt-delete"},
    {"info", "Info", "tt-info"},
    {"edit", "Edit", "tt-copy"},
    {"more", "More", "tt-more"},
}};

std::string textOf(const SourceItem &item)
{
    return lower(item.name + " " + item.label + " " + item.description);
}

bool copiesImage(const SourceItem &item)
{
    const std::string text = textOf(item);
    return hasWord(text, {"copy image", "copyimage"}) && !hasWord(text, {"address", "link", "url", "location"});
}

bool savesImage(const SourceItem &item)
{
    return hasWord(textOf(item), {"save image", "saveimage", "download image"});
}

bool leads(ImageCategory c, const SourceItem &item)
{
    switch (c) {
    case ImageCategory::Organize:
        return savesImage(item);
    case ImageCategory::Edit:
        return copiesImage(item);
    case ImageCategory::Open:
        return hasWord(textOf(item), {"open image", "view image", "open"}) && !hasWord(textOf(item), {"tab", "window", " with"});
    default:
        return false;
    }
}
} // namespace

ImageCategory imageCategoryFor(const SourceItem &item)
{
    const std::string text = textOf(item);
    if (hasWord(text, {"delete", "remove", "trash"})) {
        return ImageCategory::Remove;
    }
    if (savesImage(item) || hasWord(text, {"save", "download", "wallpaper", "avatar", "set as", "move to"})) {
        return ImageCategory::Organize;
    }
    if (hasWord(text, {"copy", "rotate", "crop", "convert", "resize", "edit"})) {
        return ImageCategory::Edit;
    }
    if (hasWord(text, {"share", "send", "mail", "upload"})) {
        return ImageCategory::Share;
    }
    if (hasWord(text, {"rating", "rate ", "favorite", "favourite", "tag"})) {
        return ImageCategory::Mark;
    }
    if (hasWord(text, {"info", "propert", "detail", "metadata", "exif"})) {
        return ImageCategory::Info;
    }
    if (hasWord(text, {"open", "view", "new tab", "new window", "show"})) {
        return ImageCategory::Open;
    }
    return ImageCategory::More;
}

std::optional<ImageTarget> imageItemMenu(const SourceMenu &menu)
{
    const bool image = std::any_of(menu.items.begin(), menu.items.end(), [](const SourceItem &i) {
        return copiesImage(i) || savesImage(i);
    });
    if (!image) {
        return std::nullopt;
    }
    ImageTarget t;
    t.title = menu.title;
    t.description = menu.description;
    t.appActions = menu.items;
    t.appActionType = menu.actionType;
    t.appActionArgs = menu.actionArgs;
    return t;
}

Slice imagePie(const ImageTarget &t)
{
    std::vector<const SourceItem *> flat;
    const std::function<void(const std::vector<SourceItem> &)> collect = [&](const std::vector<SourceItem> &list) {
        for (const auto &i : list) {
            if (i.kind != SourceItem::Kind::Action || !showable(i)) {
                continue;
            }
            if (!i.children.empty() && imageCategoryFor(i) == ImageCategory::More) {
                collect(i.children);
            } else {
                flat.push_back(&i);
            }
        }
    };
    collect(t.appActions);
    std::vector<std::pair<std::string, std::string>> names;
    for (const SourceItem *i : flat) {
        names.emplace_back(i->name, i->label);
    }
    const auto keys = actionKeys(names);

    std::array<std::vector<Slice>, categoryCount> items;
    std::array<bool, categoryCount> led{};
    for (std::size_t i = 0; i < flat.size(); ++i) {
        const ImageCategory c = imageCategoryFor(*flat[i]);
        Slice s = appSlice(*flat[i], keys[i], t.appActionType, t.appActionArgs);
        if (c == ImageCategory::Remove && s.items.empty()) {
            s.control = "pull"; // rules 2.14, 2.29
        }
        auto &list = items[std::size_t(c)];
        if (!led[std::size_t(c)] && leads(c, *flat[i])) {
            led[std::size_t(c)] = true;
            list.insert(list.begin(), std::move(s));
        } else {
            list.push_back(std::move(s));
        }
    }
    auto &more = items[std::size_t(ImageCategory::More)];
    std::stable_sort(more.begin(), more.end(), [](const Slice &a, const Slice &b) {
        return lower(a.label) < lower(b.label);
    });

    Slice root;
    root.id = "image";
    // The engine wants every level named: PLACEHOLDER for an untitled image.
    root.label = t.title.empty() ? std::string("Image") : t.title;
    root.description = t.description;
    for (std::size_t c = 0; c < categoryCount; ++c) {
        Slice cat;
        cat.id = categories[c].id;
        cat.label = categories[c].label;
        cat.icon = categories[c].icon;
        const double direction = slotAngle(c, categoryCount);
        std::vector<Slice> list = std::move(items[c]);
        // Rule 2.22: Organize wears its default's icon where the artbook
        // draws it: Save image as… (Save link as…'s glyph), or Set as
        // wallpaper (the Wallpaper glyph, atlas p. 74).
        if (c == std::size_t(ImageCategory::Organize) && !list.empty()) {
            if (led[c]) {
                cat.icon = "tt-save";
            } else if (lower(list.front().label).find("wallpaper") != std::string::npos) {
                cat.icon = "tt-picture";
            }
        }
        if (c == std::size_t(ImageCategory::Share)) {
            // Share… (decision 33): one slice opening a child pie of the
            // share targets.
            std::optional<Slice> share = group("share-targets", "Share\xe2\x80\xa6", "tt-share", std::move(list), direction);
            list.clear();
            if (share) {
                list.push_back(std::move(*share));
            }
        }
        if (c == std::size_t(ImageCategory::More) || list.size() < 2) {
            cat.items = std::move(list);
        } else {
            Slice first = std::move(list.front());
            list.erase(list.begin());
            cat.items = defaultToward(std::move(first), std::move(list), direction);
        }
        cat.enabled = std::any_of(cat.items.begin(), cat.items.end(), [](const Slice &s) {
            return s.enabled;
        });
        root.items.push_back(std::move(cat));
    }
    fillMore(root);
    return root;
}

std::string imagePieDocument(const ImageTarget &target)
{
    return toMenuDocument(imagePie(target));
}

} // namespace ticktock::contextpies
