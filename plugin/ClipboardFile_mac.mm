#include "ClipboardFile.h"
#import <AppKit/AppKit.h>

juce::File midiFileInClipboard() {
    @autoreleasepool {
        NSArray* urls = [[NSPasteboard generalPasteboard] readObjectsForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
        for (NSURL* url in urls) {
            const juce::String path = juce::String::fromUTF8([[url path] UTF8String]);
            if (juce::File::isAbsolutePath(path) && juce::File(path).hasFileExtension("mid;midi")) return juce::File(path);
        }
    }
    return {};
}
