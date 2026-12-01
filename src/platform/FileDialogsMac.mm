#include "platform/FileDialogs.h"
#import <AppKit/AppKit.h>

bool FileDialogs::available()
{
    return true;
}

bool FileDialogs::chooseOpenPath(std::string &outPath)
{
    @autoreleasepool
    {
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        [panel setCanChooseFiles:YES];
        [panel setCanChooseDirectories:NO];
        [panel setAllowsMultipleSelection:NO];
        [panel setTitle:@"Apri file Assembly"];
        NSWindow *keyWindow = [NSApp keyWindow];
        NSModalResponse response = [panel runModal];
        [keyWindow makeKeyAndOrderFront:nil];
        if (response != NSModalResponseOK)
        {
            return false;
        }
        outPath = [[[panel URL] path] UTF8String];
        return true;
    }
}

bool FileDialogs::chooseSavePath(std::string &outPath)
{
    @autoreleasepool
    {
        NSSavePanel *panel = [NSSavePanel savePanel];
        [panel setTitle:@"Salva file Assembly"];
        [panel setNameFieldStringValue:@"programma.asm"];
        [panel setCanCreateDirectories:YES];
        NSWindow *keyWindow = [NSApp keyWindow];
        NSModalResponse response = [panel runModal];
        [keyWindow makeKeyAndOrderFront:nil];
        if (response != NSModalResponseOK)
        {
            return false;
        }
        outPath = [[[panel URL] path] UTF8String];
        return true;
    }
}

bool FileDialogs::chooseSaveSvgPath(std::string &outPath, const std::string &defaultName)
{
    @autoreleasepool
    {
        NSSavePanel *panel = [NSSavePanel savePanel];
        [panel setTitle:@"Esporta il diagramma di flusso"];
        [panel setNameFieldStringValue:[NSString stringWithUTF8String:defaultName.c_str()]];
        [panel setCanCreateDirectories:YES];
        NSWindow *keyWindow = [NSApp keyWindow];
        NSModalResponse response = [panel runModal];
        [keyWindow makeKeyAndOrderFront:nil];
        if (response != NSModalResponseOK)
        {
            return false;
        }
        outPath = [[[panel URL] path] UTF8String];
        return true;
    }
}
