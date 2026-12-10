// AI が作った道具（src/tools/）で使う、文字列の小さな助け。
// src/tools/ は Google C++ Style Guide の書き方で書いている。
// 自分で書くコード（src/game/）と、ひと目で見分けられるようにするため。

#ifndef SRC_TOOLS_TOOL_TEXT_H_
#define SRC_TOOLS_TOOL_TEXT_H_

// ImGui は UTF-8 の文字しか読めない。ソースは BOM 付き UTF-8 だが、MSVC は
// ふつうの "..." を Shift_JIS に直して exe に入れる。そのため、窓に出す日本語は
// u8"..." で書き、この関数で ImGui に渡せる const char* にする。
// 例: ImGui::Button(U8(u8"保存"));
inline const char* U8(const char8_t* text) {
  return reinterpret_cast<const char*>(text);
}

#endif  // SRC_TOOLS_TOOL_TEXT_H_
