#include "MenuCommon.h"
#include "../ui/CardRows.h"
#include "../ui/Strings.h"
#include "../Placement.h"
#include "../ReadableText.h"

namespace {

struct Edit {
  bool read = false;
  std::string tag;
  std::string shown;
  char text[1024] = {};
};

// CThing: the names the quests know it by
std::string ScriptString(CThing *thing, int offset) {
  auto *value = reinterpret_cast<CCharString *>(reinterpret_cast<char *>(thing) + offset);
  const char *text = value->GetStringData();
  return text ? text : "";
}

bool HeldByScript(CThing *thing) {
  // the list of the things the scripts hold
  char *scripts = *reinterpret_cast<char **>(0x13B89FC);
  if (!scripts || !*reinterpret_cast<void **>(scripts + 4))
    return false;
  return CallMethodAndReturn<bool, 0x4C7E70, CThing *>(thing);
}

void DrawScript(CThing *object) {
  const std::string &none = GetLang().ReadString("ObjData", "od_script_none", "none");
  const std::string name = ScriptString(object, 0x74), data = ScriptString(object, 0x78);
  ImGui::TextWrapped(GetLang().ReadString("ObjData", "od_script_name", "Name for scripts: %s").c_str(),
                     name.empty() ? none.c_str() : name.c_str());
  ImGui::TextWrapped(GetLang().ReadString("ObjData", "od_script_data", "Data for scripts: %s").c_str(),
                     data.empty() ? none.c_str() : data.c_str());
  ImGui::Text(GetLang().ReadString("ObjData", "od_script_held", "Held by a script now: %s").c_str(),
              HeldByScript(object) ? GetLang().ReadString("ObjData", "od_is_yes", "Yes").c_str()
                                   : GetLang().ReadString("ObjData", "od_is_no", "No").c_str());
}

// what is typed for the thing, read again when the game gives it another text
Edit &EditOf(CThing *object) {
  // by uid
  static std::map<uint64_t, Edit> edits;
  const uint64_t uid = *reinterpret_cast<const uint64_t *>(reinterpret_cast<const char *>(object) + 0x18);
  if (edits.size() > 64 && !edits.count(uid))
    edits.clear();
  Edit &edit = edits[uid];
  const std::string tag = ReadableText::Tag(object);
  if (!edit.read || edit.tag != tag) {
    edit.read = true;
    edit.tag = tag;
    edit.shown = ReadableText::Shown(tag);
    strncpy_s(edit.text, edit.shown.c_str(), _TRUNCATE);
  }
  return edit;
}

const std::string &CardText(const char *key) { return NewMenuText("NewMenu", key); }

} // namespace

void DrawReadable(CThing *object) {
  if (!ReadableText::Is(object))
    return;
  if (!ImGui::CollapsingHeader(GetLang().ReadString("ObjData", "od_readable", "Text").c_str()))
    return;

  Edit &edit = EditOf(object);
  const std::string tag = edit.tag;

  ImGui::TextUnformatted(GetLang().ReadString("ObjData", "od_text_now", "The player reads:").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("ObjData", "od_text_help",
                                 "Your text is kept with the layout of the editor: set the text, "
                                 "save the layout in the build window, and it comes back when the "
                                 "region loads. A quest can write its own text over it.")
                     .c_str());
  ImGui::TextWrapped("%s", edit.shown.empty()
                               ? GetLang().ReadString("ObjData", "od_text_empty", "nothing, there is no text").c_str()
                               : edit.shown.c_str());
  if (edit.shown != tag)
    ImGui::TextDisabled("%s", tag.c_str());
  if (ReadableText::ReadByQuest(object))
    ImGui::TextWrapped("%s", GetLang()
                                 .ReadString("ObjData", "od_text_quest",
                                             "The game does not show this text itself, only a quest can.")
                                 .c_str());

  ImGui::PushItemWidth(-FLT_MIN);
  ImGui::InputText("##readabletext", edit.text, sizeof(edit.text));
  ImGui::PopItemWidth();
  ImGui::BeginDisabled(!edit.text[0] || edit.shown == edit.text);
  if (ImGui::Button(GetLang().ReadString("ObjData", "od_text_set", "Set Text").c_str())) {
    const std::string text = edit.text;
    WorldActions::QueueOnThing(object, [text](CWorld *, CThing *object) { ReadableText::Set(object, text); });
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  std::string original;
  ImGui::BeginDisabled(!ReadableText::Original(object, original));
  if (ImGui::Button(GetLang().ReadString("ObjData", "od_text_restore", "Restore Game Text").c_str()))
    WorldActions::QueueOnThing(object, [](CWorld *, CThing *object) { ReadableText::Restore(object); });
  ImGui::EndDisabled();
  if (Placement::Unsaved()) {
    ImGui::SameLine();
    ImGui::TextDisabled("%s", GetLang().ReadString("ObjData", "od_text_unsaved", "the layout is not saved").c_str());
  }
  DrawScript(object);
}

void DrawReadableCard(CThing *object) {
  if (!ReadableText::Is(object))
    return;
  Edit &edit = EditOf(object);
  CardRows::Heading(CardText("card_text"));
  CardRows::Note(CardText("card_player_reads"));
  ImGui::InputTextMultiline("##readabletext", edit.text, sizeof(edit.text),
                            {-FLT_MIN, ImGui::GetTextLineHeight() * 3.0f + ImGui::GetStyle().FramePadding.y * 2});
  CardRows::Hint(CardText("card_text"), CardText("card_text_hint"));
  if (ReadableText::ReadByQuest(object))
    CardRows::Note(GetLang().ReadString("ObjData", "od_text_quest",
                                        "The game does not show this text itself, only a quest can."));

  ImGui::BeginDisabled(!edit.text[0] || edit.shown == edit.text);
  if (CardRows::Button(CardText("card_text_set"), ButtonLook::Primary, CardText("card_text_set_hint"))) {
    const std::string text = edit.text;
    WorldActions::QueueOnThing(object, [text](CWorld *, CThing *object) { ReadableText::Set(object, text); });
  }
  ImGui::EndDisabled();
  std::string original;
  if (ReadableText::Original(object, original) &&
      CardRows::Button(CardText("card_text_restore"), ButtonLook::Plain, CardText("card_text_restore_hint")))
    WorldActions::QueueOnThing(object, [](CWorld *, CThing *object) { ReadableText::Restore(object); });
  CardRows::NewLine();
  if (Placement::Unsaved())
    CardRows::Note(GetLang().ReadString("ObjData", "od_text_unsaved", "the layout is not saved"));
  if (DeveloperMode())
    DrawScript(object);
}
