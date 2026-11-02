// RTComp.dll: the "runtime compiler" that turns the players' logos
// (Logo\Current\HerFig_<n>.png, 20x20, 24 bit) into Gfx file 1 (.gfx,
// .gil, palettes and their index) for the game settings screen. The DLL
// has no export but GetLibInstance (0x10004650); S4_Main calls the
// instance through its vtable (0x100190AC, five entries). The instance
// (0x50 bytes, 0x100026D0) is made when the DLL is attached (0x100045A0).
//
// The compile reads the PNGs with libpng 1.0.6 (third_party, unmodified),
// reduces each logo to 253 colours (an octree), puts it into a 22x22
// picture with magenta as transparent and writes it in the GUI images'
// run-length code with shaded palettes in 565, 555 and 4444.
#ifndef RTCOMP_H
#define RTCOMP_H

class IRTComp {
public:
    IRTComp();                         // 0x100026D0
    ~IRTComp();                        // 0x100026F0

    // +0x00 (0x10002720): the folder the PNGs and the compiled files are
    // in; 0 when set, 1 when path is empty or not a folder.
    int SetWorkingPath(const char *path);
    // +0x04 (0x100027F0): the 8 player colours, 3 bytes each.
    int SetPlayerColours(const unsigned char *colours);
    // +0x08 (0x10002830): compiles HerFig_0..count-1.png of the working
    // path into its 1.*; 0 when done, else an error code (1 no folder, 2
    // no path, 3-11 the PNG, 12 an output file, 13 count not 1-8).
    int Compile(int count);
    // +0x0C (0x10003570): the file the last compile failed on, or NULL.
    const char *GetErrorFile() const { return m_errorFile; }
    // +0x10 (0x10003580): width, height and bits per pixel of a PNG;
    // false when it cannot be read.
    bool GetPngInfo(const char *path, unsigned int *width, unsigned int *height,
                    unsigned int *bits);

private:
    void SetErrorFile(const char *name);         // 0x100036A0

    char *m_path;                      // +0x04
    char *m_errorFile;                 // +0x08
    unsigned char m_colours[8][3];     // +0x0C
    bool m_bColours;                   // +0x24
};

// GetLibInstance (0x10004650): the instance, S4_Main's 0x007B93E8.
IRTComp *RTCompGetLibInstance();

#endif
