// S4_Main.exe: a scrolling text box (class name and file inferred;
// 0x00572750-0x00572B30): a long text shown from one of its lines on in a
// text pointer control, the lines found by measuring the text in a hidden
// control of the same width (IGuiEngine::GetWrapPosition).
#ifndef S4MAIN_TEXTBOX_H
#define S4MAIN_TEXTBOX_H

class CTextBox {
public:
    // 0x00572750
    CTextBox(int measureDialog, int measureControl, int showDialog, int showControl, int visibleLines);
    void SetText(const char *text);    // 0x00572B30: from the first line
    void ScrollUp();                   // 0x005727A0
    void ScrollDown();                 // 0x005727E0

private:
    enum { kMaxLines = 500 };

    void Layout();                                 // 0x00572AE0
    const char *NextLine(const char *line);        // 0x00572830
    static const char *LineEnd(const char *line, const char *wrap);  // 0x00572A70

    const char *m_pLines[kMaxLines];   // +0x000: where each line starts
    int m_nLines;                      // +0x7D0
    int m_nTop;                        // +0x7D4: the first line shown
    int m_nMeasureDialog;              // +0x7D8
    int m_nMeasureControl;             // +0x7DC
    int m_nShowDialog;                 // +0x7E0
    int m_nShowControl;                // +0x7E4
    int m_nVisibleLines;               // +0x7E8
    const char *m_pText;               // +0x7EC
};

#endif
