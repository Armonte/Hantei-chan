#pragma once
#include "ui_style.h"
#include "../i18n.h"
#include <cmath>
#include <cstdlib>
#include <string>

namespace ui {
// Mouse wheel over the last item: +1 / -1 per notch, else 0 (#159). The item takes the wheel only once the mouse was
// moved onto it, and not while a pane is being scrolled, so scrolling a pane never edits the field that passes under
// the cursor.
inline int WheelStep() {
    static ImGuiID armed=0,hovered=0;
    static int lastFrame=-1;
    static double lastPaneScroll=-1.0;
    const ImGuiIO& io=ImGui::GetIO();
    const int now=ImGui::GetFrameCount();
    if(io.MouseWheel!=0.f && armed==0) lastPaneScroll=ImGui::GetTime();
    const ImGuiID id=ImGui::GetItemID();
    if(!id || !ImGui::IsItemHovered()) {if(armed==id) armed=0;return 0;}
    if(hovered!=id || now-lastFrame>1) {armed=0;hovered=id;}
    lastFrame=now;
    if(armed!=id && (io.MouseDelta.x!=0.f || io.MouseDelta.y!=0.f) && ImGui::GetTime()-lastPaneScroll>0.4) armed=id;
    if(armed!=id) return 0;
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
    return io.MouseWheel>0.f?1:io.MouseWheel<0.f?-1:0;
}
inline bool WheelInt(int* v,int step=1) {
    const int s=WheelStep()*(ImGui::GetIO().KeyShift?10:1); if(!s) return false; *v+=s*step; return true;
}
inline bool WheelFloat(float* v,float step) {
    const int s=WheelStep(); if(!s) return false; *v=std::round((*v+s*step)*10000.f)/10000.f; return true;
}
// A combo whose value is the list index, with the wheel stepping through the list (up = previous entry).
inline bool WheelCombo(const char* label,int* v,const char* const* items,int count) {
    if(i18n::Combo(label,v,items,count)) return true;
    const int s=WheelStep();
    if(!s || *v<0 || *v>=count) return false;
    const int next=std::clamp(*v-s,0,count-1);
    if(next==*v) return false;
    *v=next; return true;
}
// Combo over "N: name" entries (#156). The number field stays under the list and has the focus when the list opens:
// typing a number scrolls to that entry, Enter sets it (`custom`: also a number that is not in the list).
inline bool NumberCombo(const char* label,const char* preview,int* value,const char* const* items,int count,bool custom=true) {
    if(!ImGui::BeginCombo(label,preview,ImGuiComboFlags_HeightLargest)) return false;
    static char typed[16]; static int seek=-1;
    const bool opened=ImGui::IsWindowAppearing();
    if(opened) {typed[0]=0;seek=-1;}
    auto number=[&](int i,int* n) {return sscanf(items[i],"%d:",n)==1;};
    bool changed=false,scroll=opened;
    int n=0;
    float w=ImGui::GetContentRegionAvail().x;
    for(int i=0;i<count;++i) w=std::max(w,ImGui::CalcTextSize(TXT(items[i])).x+ImGui::GetStyle().ScrollbarSize+ImGui::GetStyle().FramePadding.x*2);
    const float footer=ImGui::GetFrameHeightWithSpacing()+ImGui::GetStyle().ItemSpacing.y*2;
    const float row=ImGui::GetTextLineHeightWithSpacing();
    // The field is submitted first (its text drives the list) and drawn below it.
    const ImVec2 top=ImGui::GetCursorPos();
    const float listH=row*std::min(count,16)+ImGui::GetStyle().ItemSpacing.y;
    ImGui::SetCursorPosY(top.y+listH+footer-ImGui::GetFrameHeightWithSpacing());
    if(opened) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(Em(5));
    const bool enter=ImGui::InputTextWithHint("##number",TXT("number"),typed,sizeof typed,ImGuiInputTextFlags_CharsDecimal|ImGuiInputTextFlags_EnterReturnsTrue);
    if(ImGui::IsItemEdited()) {
        seek=-1;
        // exact number first, else the first one starting with the typed digits
        for(int pass=0;pass<2 && seek<0 && typed[0];++pass) for(int i=0;i<count;++i) {
            if(!number(i,&n)) continue;
            const std::string s=std::to_string(n);
            if(pass==0?s==typed:s.compare(0,strlen(typed),typed)==0) {seek=i;break;}
        }
        scroll=seek>=0;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s",custom?TXT("Custom value: type, Enter to set"):TXT("Type to find, Enter to set"));
    const ImVec2 end=ImGui::GetCursorPos();
    ImGui::SetCursorPos(top);
    if(ImGui::BeginChild("##numbers",ImVec2(w,listH))) {
        for(int i=0;i<count;++i) {
            const bool known=number(i,&n), selected=known && n==*value;
            if(ImGui::Selectable(TXT(items[i]),seek>=0?i==seek:selected) && known) {*value=n;changed=true;ImGui::CloseCurrentPopup();}
            if(scroll && (seek>=0?i==seek:selected)) ImGui::SetScrollHereY(.5f);
        }
    }
    ImGui::EndChild();
    ImGui::SetCursorPos(end);
    ImGui::Dummy(ImVec2(0,0));
    if(enter && typed[0]) {
        char* stop=nullptr; const long v=strtol(typed,&stop,10);
        bool ok=stop && !*stop && custom;
        for(int i=0;i<count && !ok && stop && !*stop;++i) ok=number(i,&n) && n==v;
        if(!custom && !ok && seek>=0 && number(seek,&n)) {*value=n;changed=true;}
        else if(ok) {*value=int(v);changed=true;}
        if(changed) ImGui::CloseCurrentPopup();
    }
    ImGui::EndCombo();
    return changed;
}
// Preview text of a NumberCombo: the entry's text, or "Custom: N".
inline std::string NumberPreview(int value,const char* const* items,int count) {
    int n=0;
    for(int i=0;i<count;++i) if(sscanf(items[i],"%d:",&n)==1 && n==value) return TXT(items[i]);
    char b[64]; snprintf(b,sizeof b,TXT("Custom: %d"),value); return b;
}
inline void AxisLabel(int axis) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(AxisColor(axis), "%s", axis == 0 ? "X" : axis == 1 ? "Y" : "Z");
    ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::SetNextItemWidth(-FLT_MIN);
}
inline void RowLabel(const char* label) {
    ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(TXT(label));
}
inline bool InlineInt(const char* label, int* value, float width) {
    ImGui::PushID(label); RowLabel(label); ImGui::SameLine(); ImGui::SetNextItemWidth(width);
    const bool changed=ImGui::InputInt("##value",value,0,0); ImGui::PopID(); return changed;
}
inline bool InlineFloat(const char* label, float* value, float width) {
    ImGui::PushID(label); RowLabel(label); ImGui::SameLine(); ImGui::SetNextItemWidth(width);
    const bool changed=ImGui::InputFloat("##value",value,0,0); ImGui::PopID(); return changed;
}
inline bool AxisFlags(unsigned* flags, int axis) {
    bool changed=false; ImGui::BeginGroup();ImGui::PushID(axis);
    // AS source contract: bits4..7 are X, bits0..3 are Y. Preserve all other bits.
    for(int bit=0;bit<4;++bit) {
        if(bit) ImGui::SameLine(0,2);
        ImGui::PushID(bit); const unsigned mask=1u<<(bit+(axis==0?4:0));
        const float side=ImGui::GetFrameHeight()*.75f;
        const auto p=ImGui::GetCursorScreenPos();
        if(ImGui::InvisibleButton("##flag",ImVec2(side,side))) {*flags^=mask;changed=true;}
        ImGui::GetWindowDrawList()->AddRectFilled(p,ImVec2(p.x+side,p.y+side),ImGui::GetColorU32(ImGui::IsItemHovered()?ImGuiCol_FrameBgHovered:ImGuiCol_FrameBg));
        if(*flags&mask) ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x+3,p.y+3),ImVec2(p.x+side-3,p.y+side-3),ImGui::GetColorU32(ImGuiCol_CheckMark));
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s: %s (bit %d)",axis==0?"X":"Y",bit==0?"Set speed":bit==1?"Add speed":"Unknown",bit+(axis==0?4:0));
        ImGui::PopID();
    }
    ImGui::PopID();ImGui::EndGroup();return changed;
}
inline void InspectorItem(const char* name) {
    const auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
    auto* storage=ImGui::GetStateStorage();const auto key=ImHashStr(name);
    storage->SetFloat(key,a.x);storage->SetFloat(key+1,a.y);storage->SetFloat(key+2,b.x);storage->SetFloat(key+3,b.y);
}
inline bool AxisFloats(const char* id,float* values,int count,float speed,float wheelStep=0.f) {
    ImGui::PushID(id);bool edited=false;
    const float total=ImGui::GetContentRegionAvail().x;
    const float cell=(total-ImGui::GetStyle().ItemSpacing.x*(count-1))/count;
    for(int axis=0;axis<count;++axis) {
        if(axis) ImGui::SameLine();
        ImGui::PushID(axis);
        AxisLabel(axis);ImGui::SetNextItemWidth(std::max(1.f,cell-LabelTextW("X")-ImGui::GetStyle().ItemInnerSpacing.x));
        ImGui::DragFloat("##value",&values[axis],speed);edited|=ImGui::IsItemDeactivatedAfterEdit();
        if(wheelStep>0.f) edited|=WheelFloat(&values[axis],wheelStep);
        ImGui::PopID();
    }
    ImGui::PopID();return edited;
}
inline bool BeginInspectorTable(const char* id,int columns) {
    return ImGui::BeginTable(id,columns,ImGuiTableFlags_SizingStretchSame|ImGuiTableFlags_NoSavedSettings|ImGuiTableFlags_NoClip);
}
inline void InspectorCell(int row,int column) {
    if(column==0) ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(column); ImGui::SetNextItemWidth(-FLT_MIN);
}
}
