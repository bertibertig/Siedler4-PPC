// S4_Main.exe: CTextBox (see TextBox.h). The original steps through the
// text with the _mbs functions; the port's texts are single-byte.

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "GuiEngine2/GuiEngine.h"
#include "Main/TextBox.h"

CTextBox::CTextBox(int measureDialog, int measureControl, int showDialog, int showControl, int visibleLines)
    : m_nLines(0), m_nTop(0), m_nMeasureDialog(measureDialog), m_nMeasureControl(measureControl),
      m_nShowDialog(showDialog), m_nShowControl(showControl), m_nVisibleLines(visibleLines), m_pText(NULL)
{
    memset(m_pLines, 0, sizeof(m_pLines));
}

void CTextBox::SetText(const char *text)
{
    m_pText = text;
    Layout();
    m_nTop = 0;
    g_pGuiEngine->SetText(m_nShowDialog, m_nShowControl, m_pLines[0]);
}

void CTextBox::ScrollUp()
{
    if (m_nTop > 0) {
        --m_nTop;
        g_pGuiEngine->SetText(m_nShowDialog, m_nShowControl, m_pLines[m_nTop]);
    }
}

// As in the original, one line past the last full page can be reached.
void CTextBox::ScrollDown()
{
    if (m_nTop <= m_nLines - m_nVisibleLines) {
        ++m_nTop;
        g_pGuiEngine->SetText(m_nShowDialog, m_nShowControl, m_pLines[m_nTop]);
    }
}

void CTextBox::Layout()
{
    const char *line = m_pText;

    m_nLines = 0;
    for (int i = 0; i < kMaxLines; ++i) {
        ++m_nLines;
        m_pLines[i] = line;
        if ((line = NextLine(line)) == NULL)
            return;
    }
}

// The start of the line after one: the measured wrap position, moved back
// to the last space when it falls inside a word (a word longer than the
// line is cut), or an earlier line break. NULL after the last line. Not
// yet: the Chinese and Korean rules (language 6, 7).
const char *CTextBox::NextLine(const char *line)
{
    g_pGuiEngine->SetText(m_nMeasureDialog, m_nMeasureControl, line);
    int count = g_pGuiEngine->GetWrapPosition(m_nMeasureDialog, m_nMeasureControl);
    size_t length = strlen(line);
    const char *at;

    if (g_nLanguage == 6 || g_nLanguage == 7)
        S4Log("unported: CTextBox line breaks for language %d (0x00572830)", g_nLanguage);
    if (count <= 0)
        return NULL;
    at = line + (count - 1);
    if (*at != '\n' && *at != ' ') {
        if (at + 1 < line + length && at[1] == ' ')
            return LineEnd(line, at + 2);
        while (line < at && *at != ' ')
            --at;
        if (*at != ' ')
            return LineEnd(line, line + (count - 1));
    }
    return LineEnd(line, at + 1);
}

// 0x00572A70: a "\r\n" before the wrap position ends the line there.
const char *CTextBox::LineEnd(const char *line, const char *wrap)
{
    while (line < wrap && *line != '\r')
        ++line;
    if (*line != '\r')
        return line;
    return line + 2;
}
