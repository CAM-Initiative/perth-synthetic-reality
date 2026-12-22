// The same scene and Metal engine back both choices. Launching from Finder
// reaches this window without relying on a shell or a working directory.
#import <AppKit/AppKit.h>
#include <string>

@interface PerthChoice : NSButton
@property(copy) NSString *caption;
@end

@implementation PerthChoice
- (void)drawRect:(NSRect)dirty {
    NSRect bounds = self.bounds;
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:bounds xRadius:12 yRadius:12] addClip];
    [[NSColor colorWithWhite:self.highlighted ? .24 : .15 alpha:1] setFill];
    NSRectFill(bounds);
    [self.image drawInRect:NSMakeRect(0, 0, 320, 180) fromRect:NSZeroRect
                 operation:NSCompositingOperationSourceOver fraction:self.highlighted ? .75 : 1.
            respectFlipped:YES hints:nil];
    [self.title drawAtPoint:NSMakePoint(16, 192)
             withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:20 weight:NSFontWeightSemibold],
                              NSForegroundColorAttributeName:NSColor.whiteColor}];
    [self.caption drawAtPoint:NSMakePoint(16, 221)
               withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:13],
                                NSForegroundColorAttributeName:[NSColor colorWithWhite:.78 alpha:1]}];
    [self.keyEquivalent.uppercaseString drawAtPoint:NSMakePoint(289, 197)
        withAttributes:@{NSFontAttributeName:[NSFont monospacedSystemFontOfSize:14 weight:NSFontWeightMedium],
                         NSForegroundColorAttributeName:[NSColor colorWithSRGBRed:1 green:.76 blue:.49 alpha:1]}];
    [NSGraphicsContext restoreGraphicsState];
}
@end

@interface PerthStart : NSObject <NSWindowDelegate>
@end
@implementation PerthStart
- (void)choose:(NSButton *)button { [NSApp stopModalWithCode:button.tag]; }
- (BOOL)windowShouldClose:(NSWindow *)window {
    [NSApp stopModalWithCode:NSModalResponseCancel];
    return NO;
}
@end

std::string choosePerthMode(int testChoice) {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    auto window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 714, 376)
        styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
          backing:NSBackingStoreBuffered defer:NO];
    window.title = @"Perth · Synthetic Reality";
    window.releasedWhenClosed = NO;
    window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    window.backgroundColor = [NSColor colorWithSRGBRed:.061 green:.078 blue:.101 alpha:1];
    auto controller = [PerthStart new];
    window.delegate = controller;
    auto label = [&](NSString *text, CGFloat size, CGFloat y, NSColor *color) {
        auto field = [NSTextField labelWithString:text];
        field.font = [NSFont systemFontOfSize:size weight:size > 15 ? NSFontWeightSemibold : NSFontWeightRegular];
        field.textColor = color;
        [field sizeToFit];
        [field setFrameOrigin:NSMakePoint(28, y)];
        [window.contentView addSubview:field];
    };
    label(@"Explore Perth", 28, 314, NSColor.whiteColor);
    label(@"Map © OpenStreetMap contributors  ·  Bus times: Transperth, free of charge at www.transperth.wa.gov.au", 12, 15,
          NSColor.secondaryLabelColor);
    auto card = [&](int tag, NSString *title, NSString *caption, NSString *key, NSString *file) {
        auto button = [[PerthChoice alloc] initWithFrame:NSMakeRect(28 + (tag - 1) * 338, 46, 320, 254)];
        button.title = title;
        button.caption = caption;
        button.bordered = NO;
        button.keyEquivalent = key;
        button.keyEquivalentModifierMask = 0;
        button.image = [[NSImage alloc] initWithContentsOfFile:[@"docs/images" stringByAppendingPathComponent:file]];
        button.target = controller;
        button.action = @selector(choose:);
        button.tag = tag;
        button.accessibilityLabel = title;
        button.accessibilityHelp = caption;
        [window.contentView addSubview:button];
        return button;
    };
    auto fly = card(1, @"Aerial", @"Fly anywhere over the live city.", @"a", @"swan.jpg");
    auto drive = card(2, @"Street", @"Drive, open the door and walk.", @"s", @"foreshore-cruise.jpg");
    [window center];
    [NSApp activateIgnoringOtherApps:YES];
    if (testChoice) {
        auto selected = testChoice == 1 ? fly : drive;
        [selected performSelector:@selector(performClick:) withObject:nil afterDelay:.25
                          inModes:@[NSModalPanelRunLoopMode]];
    }
    NSModalResponse choice = [NSApp runModalForWindow:window];
    [window orderOut:nil];
    window.delegate = nil;
    [window close];
    return choice == 1 ? "aerial" : choice == 2 ? "drive" : "";
}
