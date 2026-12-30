#pragma once
#include "PetFiles.hpp"
#include <deque>

namespace win {
// One immutable finish per undo point. The entire gesture, including the
// wardrobe change needed to fit an attachment, is one transaction.
class CreatorBook {
    struct Page {
        Finish finish;
        int layer = 0, mount = SCWearCollar, selected = -1, decal = -1;
    };
    Page page;
    std::deque<Page> past, next;
    std::optional<Page> start;
    int stamp = -1;
    void assign(Finish);
    void push(Page);
    void checkSelection();
  public:
    explicit CreatorBook(const Finish &f);
    const Finish original;
    uint64_t revision = 0;
    bool touched() const { return page.finish != original; }
    const Finish &finish() const { return page.finish; }
    const CreatorDesign &design() const { return page.finish.creator.get(); }
    bool canUndo() const { return bool(start) || !past.empty(); }
    bool canRedo() const { return !start && !next.empty(); }
    void begin();
    void end();
    void cancel();
    void undo(bool redo = false);
    void change(CreatorDesign);
    void restore(const Finish &);
    int layer() const { return page.layer; }
    void layer(int);
    void shiftLayer(int step);
    void clearLayer(bool all = false);
    bool mark(const vector<BrushMark> &, uint64_t);
    int stamping() const { return stamp; }
    bool setStamp(const BrushMark &, uint64_t topology, int existing = -1);
    void removeStamp();

    int mount() const { return page.mount; }
    int selected() const { return page.selected; }
    const WearPart *part() const;
    vector<WearPart> item() const;
    vector<int> indices() const;
    void chooseMount(int);
    void select(int);
    void movePart(int step);
    void deletePart(bool all = false);
    bool replacePart(const WearPart &);
    static WearPart newPart(int mount, int shape);
    enum class Fit { Ready, Conflict, Full, Invalid };
    Fit add(const vector<WearPart> &, bool replace, bool confirmed,
            const std::optional<vector<EnamelMark>> &paint = {});
    bool duplicate(bool mirror);

    int selectedDecal() const { return page.decal; }
    const EnamelMark *decal() const;
    vector<int> decalIndices() const;
    vector<EnamelMark> enamel() const;
    void selectDecal(int);
    bool addDecal(const EnamelMark &);
    bool replaceDecal(const EnamelMark &);
    void moveDecal(int step);
    void deleteDecal(bool all = false);
};

struct DrawerItem {
    wstring name;
    vector<WearPart> parts;
    vector<EnamelMark> decals;
    bool operator==(const DrawerItem &) const = default;
};
struct CreatorStore {
    static constexpr size_t capacity = 48;
    wstring folder, file;
    CreatorStore(const wstring &directory, const wstring &id, const wstring &body);
    bool hasDraft() const;
    void save(const Profile &) const;
    PetDraft read() const;
    void discard() const;
    vector<DrawerItem> drawer() const;
    void keep(const vector<DrawerItem> &) const;
};
} // namespace win
