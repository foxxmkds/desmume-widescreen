// SPDX-License-Identifier: GPL-2.0-or-later
#include "../../../texture_pack_settings.h"

static NSString *NDSPackStringFromUTF8(const std::string &value)
{
    if (value.empty()) {
        return @"";
    }
    NSString *str = [[[NSString alloc] initWithBytes:value.data()
                                              length:value.size()
                                            encoding:NSUTF8StringEncoding] autorelease];
    if (str == nil) {
        str = [NSString stringWithCString:value.c_str() encoding:NSISOLatin1StringEncoding];
    }
    return (str != nil) ? str : @"";
}

static std::string NDSPackUTF8FromString(NSString *value)
{
    if (value == nil) {
        return std::string();
    }
    const char *utf8 = [value UTF8String];
    return (utf8 != NULL) ? std::string(utf8) : std::string();
}

static NSTextField *NDSPackMakeLabel(NSRect frame,
                                     NSString *text,
                                     NSFont *font,
                                     NSColor *color,
                                     NSTextAlignment alignment)
{
    NSTextField *label = [[[NSTextField alloc] initWithFrame:frame] autorelease];
    [label setStringValue:(text != nil) ? text : @""];
    [label setBezeled:NO];
    [label setDrawsBackground:NO];
    [label setEditable:NO];
    [label setSelectable:NO];
    [label setFont:font];
    [label setTextColor:color];
    [label setAlignment:alignment];
    [label setUsesSingleLineMode:YES];
    [label setLineBreakMode:NSLineBreakByTruncatingTail];
    return label;
}

static NSTextField *NDSPackMakeWrappingLabel(NSRect frame,
                                             NSString *text,
                                             NSFont *font,
                                             NSColor *color)
{
    NSTextField *label = NDSPackMakeLabel(frame, text, font, color, NSTextAlignmentLeft);
    [label setUsesSingleLineMode:NO];
    [label setLineBreakMode:NSLineBreakByWordWrapping];
    [[label cell] setWraps:YES];
    [label setMaximumNumberOfLines:2];
    return label;
}

static NSTextField *NDSPackMakePathField(NSRect frame, NSString *placeholder)
{
    NSTextField *field = [[[NSTextField alloc] initWithFrame:frame] autorelease];
    [field setEditable:YES];
    [field setSelectable:YES];
    [field setBezeled:YES];
    [field setBezelStyle:NSTextFieldSquareBezel];
    [field setFont:[NSFont systemFontOfSize:[NSFont systemFontSize]]];
    [field setUsesSingleLineMode:YES];
    [field setPlaceholderString:placeholder];
    [[field cell] setWraps:NO];
    [[field cell] setScrollable:YES];
    return field;
}

static NSButton *NDSPackMakeCheckbox(NSRect frame, NSString *title)
{
    NSButton *button = [[[NSButton alloc] initWithFrame:frame] autorelease];
    [button setButtonType:NSButtonTypeSwitch];
    [button setTitle:title];
    [button setFont:[NSFont systemFontOfSize:[NSFont systemFontSize]]];
    return button;
}

static NSButton *NDSPackMakePushButton(NSRect frame, NSString *title, id target, SEL action)
{
    NSButton *button = [[[NSButton alloc] initWithFrame:frame] autorelease];
    [button setButtonType:NSButtonTypeMomentaryPushIn];
    [button setBezelStyle:NSBezelStyleRounded];
    [button setTitle:title];
    [button setFont:[NSFont systemFontOfSize:[NSFont systemFontSize]]];
    [button setTarget:target];
    [button setAction:action];
    return button;
}

@interface NDSPackSettingsController : NSObject <NSWindowDelegate> {
@private
    NSPanel *_panel;
    NSTimer *_statsTimer;
    NSTextField *_loadedValueLabel;
    NSTextField *_memoryValueLabel;
    NSTextField *_capturedValueLabel;
    NSTextField *_pendingLabel;
    NSButton *_packEnabledCheckbox;
    NSTextField *_packPathField;
    NSButton *_dumpEnabledCheckbox;
    NSTextField *_dumpPathField;
    NSTextField *_errorLabel;
    BOOL _hasLastStats;
    size_t _lastLoaded;
    size_t _lastResidentBytes;
    size_t _lastCaptured;
    BOOL _lastPending;
}

- (void)runModal;
- (void)teardown;
- (void)startTimer;
- (void)stopTimer;
- (void)refreshStats:(NSTimer *)timer;
- (void)chooseDirectoryForField:(NSTextField *)field title:(NSString *)title;
- (void)choosePackPath:(id)sender;
- (void)chooseDumpPath:(id)sender;
- (void)applyClicked:(id)sender;
- (void)cancelClicked:(id)sender;

@end

@implementation NDSPackSettingsController

- (id)init
{
    self = [super init];
    if (self == nil) {
        return nil;
    }

    const CGFloat panelWidth = 540.0;
    const CGFloat panelHeight = 406.0;
    const CGFloat margin = 20.0;
    const CGFloat innerWidth = panelWidth - (2.0 * margin);

    _panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0.0, 0.0, panelWidth, panelHeight)
                                        styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
                                          backing:NSBackingStoreBuffered
                                            defer:NO];
    [_panel setTitle:@"HD Texture Packs"];
    [_panel setReleasedWhenClosed:NO];
    [_panel setDelegate:self];

    NSView *contentView = [_panel contentView];
    NSFont *regularFont = [NSFont systemFontOfSize:[NSFont systemFontSize]];
    NSFont *smallFont = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
    NSFont *monoDigitFont = [NSFont monospacedDigitSystemFontOfSize:[NSFont systemFontSize]
                                                             weight:NSFontWeightRegular];

    NSTextField *guidanceLabel = NDSPackMakeWrappingLabel(
        NSMakeRect(margin, 356.0, innerWidth, 34.0),
        @"Use SoftRasterizer for replacements and captures. Changes apply on the next rendered frame and last until you quit.",
        smallFont,
        [NSColor secondaryLabelColor]);
    [contentView addSubview:guidanceLabel];

    NSBox *statsBox = [[[NSBox alloc] initWithFrame:NSMakeRect(margin, 236.0, innerWidth, 108.0)] autorelease];
    [statsBox setBoxType:NSBoxPrimary];
    [statsBox setTitle:@"Live Statistics"];
    [statsBox setTitlePosition:NSAtTop];
    [contentView addSubview:statsBox];
    [statsBox layoutSubtreeIfNeeded];

    NSView *statsContent = [statsBox contentView];
    const NSRect statsBounds = [statsContent bounds];
    const CGFloat rowHeight = 18.0;
    const CGFloat rowStep = 23.0;
    const CGFloat midY = (statsBounds.size.height - rowHeight) * 0.5;
    const CGFloat row0Y = midY + rowStep;
    const CGFloat row1Y = midY;
    const CGFloat row2Y = midY - rowStep;
    const CGFloat labelX = 12.0;
    const CGFloat labelW = 132.0;
    const CGFloat valueX = 150.0;
    const CGFloat valueW = 172.0;
    const CGFloat pendingX = 326.0;
    const CGFloat pendingW = (statsBounds.size.width > pendingX + 12.0) ? (statsBounds.size.width - pendingX - 12.0) : 140.0;

    [statsContent addSubview:NDSPackMakeLabel(NSMakeRect(labelX, row0Y, labelW, rowHeight),
                                              @"Loaded textures:",
                                              regularFont,
                                              [NSColor secondaryLabelColor],
                                              NSTextAlignmentLeft)];
    _loadedValueLabel = NDSPackMakeLabel(NSMakeRect(valueX, row0Y, valueW, rowHeight),
                                         @"0",
                                         monoDigitFont,
                                         [NSColor labelColor],
                                         NSTextAlignmentLeft);
    [statsContent addSubview:_loadedValueLabel];

    _pendingLabel = NDSPackMakeLabel(NSMakeRect(pendingX, row0Y, pendingW, rowHeight),
                                     @"",
                                     smallFont,
                                     [NSColor secondaryLabelColor],
                                     NSTextAlignmentRight);
    [_pendingLabel setHidden:YES];
    [statsContent addSubview:_pendingLabel];

    [statsContent addSubview:NDSPackMakeLabel(NSMakeRect(labelX, row1Y, labelW, rowHeight),
                                              @"Texture memory:",
                                              regularFont,
                                              [NSColor secondaryLabelColor],
                                              NSTextAlignmentLeft)];
    _memoryValueLabel = NDSPackMakeLabel(NSMakeRect(valueX, row1Y, valueW, rowHeight),
                                         @"0.00 / 256 MiB",
                                         monoDigitFont,
                                         [NSColor labelColor],
                                         NSTextAlignmentLeft);
    [statsContent addSubview:_memoryValueLabel];

    [statsContent addSubview:NDSPackMakeLabel(NSMakeRect(labelX, row2Y, labelW, rowHeight),
                                              @"Saved captures:",
                                              regularFont,
                                              [NSColor secondaryLabelColor],
                                              NSTextAlignmentLeft)];
    _capturedValueLabel = NDSPackMakeLabel(NSMakeRect(valueX, row2Y, valueW, rowHeight),
                                           @"0",
                                           monoDigitFont,
                                           [NSColor labelColor],
                                           NSTextAlignmentLeft);
    [statsContent addSubview:_capturedValueLabel];

    NSBox *separator = [[[NSBox alloc] initWithFrame:NSMakeRect(margin, 224.0, innerWidth, 1.0)] autorelease];
    [separator setBoxType:NSBoxSeparator];
    [contentView addSubview:separator];

    const CGFloat chooseWidth = 90.0;
    const CGFloat chooseGap = 8.0;
    const CGFloat pathWidth = innerWidth - chooseWidth - chooseGap;
    const CGFloat chooseX = margin + pathWidth + chooseGap;

    _packEnabledCheckbox = NDSPackMakeCheckbox(NSMakeRect(margin, 192.0, innerWidth, 20.0),
                                               @"Enable texture pack");
    [contentView addSubview:_packEnabledCheckbox];

    _packPathField = NDSPackMakePathField(NSMakeRect(margin, 162.0, pathWidth, 24.0),
                                          @"Absolute path to existing texture pack folder");
    [contentView addSubview:_packPathField];

    NSButton *packChooseButton = NDSPackMakePushButton(NSMakeRect(chooseX, 158.0, chooseWidth, 32.0),
                                                       @"Choose…",
                                                       self,
                                                       @selector(choosePackPath:));
    [contentView addSubview:packChooseButton];

    _dumpEnabledCheckbox = NDSPackMakeCheckbox(NSMakeRect(margin, 128.0, innerWidth, 20.0),
                                               @"Capture original textures");
    [contentView addSubview:_dumpEnabledCheckbox];

    _dumpPathField = NDSPackMakePathField(NSMakeRect(margin, 98.0, pathWidth, 24.0),
                                          @"Absolute path to existing capture folder");
    [contentView addSubview:_dumpPathField];

    NSButton *dumpChooseButton = NDSPackMakePushButton(NSMakeRect(chooseX, 94.0, chooseWidth, 32.0),
                                                       @"Choose…",
                                                       self,
                                                       @selector(chooseDumpPath:));
    [contentView addSubview:dumpChooseButton];

    _errorLabel = NDSPackMakeWrappingLabel(NSMakeRect(margin, 54.0, innerWidth, 34.0),
                                           @"",
                                           smallFont,
                                           [NSColor systemRedColor]);
    [_errorLabel setHidden:YES];
    [contentView addSubview:_errorLabel];

    const CGFloat applyWidth = 132.0;
    const CGFloat cancelWidth = 90.0;
    const CGFloat buttonGap = 10.0;
    const CGFloat applyX = panelWidth - margin - applyWidth;
    const CGFloat cancelX = applyX - buttonGap - cancelWidth;

    NSButton *cancelButton = NDSPackMakePushButton(NSMakeRect(cancelX, 14.0, cancelWidth, 32.0),
                                                   @"Cancel",
                                                   self,
                                                   @selector(cancelClicked:));
    [cancelButton setKeyEquivalent:@"\033"];
    [contentView addSubview:cancelButton];

    NSButton *applyButton = NDSPackMakePushButton(NSMakeRect(applyX, 14.0, applyWidth, 32.0),
                                                  @"Apply / Reload",
                                                  self,
                                                  @selector(applyClicked:));
    [applyButton setKeyEquivalent:@"\r"];
    [contentView addSubview:applyButton];

    [_packEnabledCheckbox setNextKeyView:_packPathField];
    [_packPathField setNextKeyView:packChooseButton];
    [packChooseButton setNextKeyView:_dumpEnabledCheckbox];
    [_dumpEnabledCheckbox setNextKeyView:_dumpPathField];
    [_dumpPathField setNextKeyView:dumpChooseButton];
    [dumpChooseButton setNextKeyView:cancelButton];
    [cancelButton setNextKeyView:applyButton];
    [applyButton setNextKeyView:_packEnabledCheckbox];
    [_panel setInitialFirstResponder:_packEnabledCheckbox];

    const nds_pack::Settings current = nds_pack::settings();
    [_packEnabledCheckbox setState:(current.packEnabled ? NSControlStateValueOn : NSControlStateValueOff)];
    [_dumpEnabledCheckbox setState:(current.dumpEnabled ? NSControlStateValueOn : NSControlStateValueOff)];
    [_packPathField setStringValue:NDSPackStringFromUTF8(current.packPath)];
    [_dumpPathField setStringValue:NDSPackStringFromUTF8(current.dumpPath)];

    [self refreshStats:nil];
    return self;
}

- (void)dealloc
{
    [self teardown];
    [_panel release];
    _panel = nil;
    [super dealloc];
}

- (void)runModal
{
    [_panel center];
    [self startTimer];
    [NSApp runModalForWindow:_panel];
    [self stopTimer];
}

- (void)teardown
{
    [self stopTimer];
    if (_panel != nil) {
        [_panel setDelegate:nil];
        [_panel orderOut:nil];
        [_panel close];
    }
}

- (void)startTimer
{
    [self stopTimer];
    _statsTimer = [[NSTimer timerWithTimeInterval:0.25
                                           target:self
                                         selector:@selector(refreshStats:)
                                         userInfo:nil
                                          repeats:YES] retain];
    NSRunLoop *mainLoop = [NSRunLoop mainRunLoop];
    [mainLoop addTimer:_statsTimer forMode:NSRunLoopCommonModes];
    [mainLoop addTimer:_statsTimer forMode:NSModalPanelRunLoopMode];
}

- (void)stopTimer
{
    if (_statsTimer != nil) {
        [_statsTimer invalidate];
        [_statsTimer release];
        _statsTimer = nil;
    }
}

- (void)refreshStats:(NSTimer *)timer
{
    (void)timer;
    const nds_pack::Stats st = nds_pack::stats();
    const BOOL isPending = st.pending ? YES : NO;
    if (_hasLastStats &&
        st.loaded == _lastLoaded &&
        st.residentBytes == _lastResidentBytes &&
        st.captured == _lastCaptured &&
        isPending == _lastPending) {
        return;
    }

    _hasLastStats = YES;
    _lastLoaded = st.loaded;
    _lastResidentBytes = st.residentBytes;
    _lastCaptured = st.captured;
    _lastPending = isPending;

    const double residentMiB = static_cast<double>(st.residentBytes) / (1024.0 * 1024.0);
    [_loadedValueLabel setStringValue:[NSString stringWithFormat:@"%zu", st.loaded]];
    [_memoryValueLabel setStringValue:[NSString stringWithFormat:@"%.2f / 256 MiB", residentMiB]];
    [_capturedValueLabel setStringValue:[NSString stringWithFormat:@"%zu", st.captured]];
    [_pendingLabel setStringValue:(isPending ? @"Pending (next frame)" : @"")];
    [_pendingLabel setHidden:!isPending];
}

- (void)chooseDirectoryForField:(NSTextField *)field title:(NSString *)title
{
    [_panel makeFirstResponder:nil];

    NSOpenPanel *openPanel = [NSOpenPanel openPanel];
    [openPanel setTitle:title];
    [openPanel setMessage:title];
    [openPanel setPrompt:@"Choose"];
    [openPanel setCanChooseFiles:NO];
    [openPanel setCanChooseDirectories:YES];
    [openPanel setAllowsMultipleSelection:NO];
    [openPanel setCanCreateDirectories:YES];

    NSString *currentPath = [field stringValue];
    if (currentPath != nil && [currentPath length] > 0 && [currentPath isAbsolutePath]) {
        BOOL isDirectory = NO;
        if ([[NSFileManager defaultManager] fileExistsAtPath:currentPath isDirectory:&isDirectory] && isDirectory) {
            [openPanel setDirectoryURL:[NSURL fileURLWithPath:currentPath isDirectory:YES]];
        }
    }

    if ([openPanel runModal] == NSModalResponseOK) {
        NSURL *selectedURL = [openPanel URL];
        if (selectedURL != nil && [selectedURL isFileURL]) {
            NSString *selectedPath = [selectedURL path];
            if (selectedPath != nil) {
                [field setStringValue:selectedPath];
                [(field == _packPathField ? _packEnabledCheckbox : _dumpEnabledCheckbox) setState:NSControlStateValueOn];
                [_errorLabel setStringValue:@""];
                [_errorLabel setHidden:YES];
            }
        }
    }
}

- (void)choosePackPath:(id)sender
{
    (void)sender;
    [self chooseDirectoryForField:_packPathField title:@"Select HD Texture Pack Folder"];
}

- (void)chooseDumpPath:(id)sender
{
    (void)sender;
    [self chooseDirectoryForField:_dumpPathField title:@"Select Texture Capture Folder"];
}

- (void)applyClicked:(id)sender
{
    (void)sender;
    [_panel makeFirstResponder:nil];

    nds_pack::Settings nextSettings;
    nextSettings.packEnabled = ([_packEnabledCheckbox state] == NSControlStateValueOn);
    nextSettings.dumpEnabled = ([_dumpEnabledCheckbox state] == NSControlStateValueOn);
    nextSettings.packPath = NDSPackUTF8FromString([_packPathField stringValue]);
    nextSettings.dumpPath = NDSPackUTF8FromString([_dumpPathField stringValue]);

    std::string error;
    if (!nds_pack::apply(nextSettings, error)) {
        NSString *message = NDSPackStringFromUTF8(error);
        if ([message length] == 0) {
            message = @"Invalid texture pack settings.";
        }
        [_errorLabel setStringValue:message];
        [_errorLabel setHidden:NO];
        NSBeep();
        return;
    }

    [_errorLabel setStringValue:@""];
    [_errorLabel setHidden:YES];
    [self stopTimer];
    [NSApp stopModalWithCode:NSModalResponseOK];
}

- (void)cancelClicked:(id)sender
{
    (void)sender;
    [self stopTimer];
    [NSApp stopModalWithCode:NSModalResponseCancel];
}

- (void)windowWillClose:(NSNotification *)notification
{
    (void)notification;
    [self stopTimer];
    if ([NSApp modalWindow] == _panel) {
        [NSApp stopModalWithCode:NSModalResponseCancel];
    }
}

@end

static void ShowTexturePackSettings(void)
{
    @autoreleasepool {
        NDSPackSettingsController *controller = [[NDSPackSettingsController alloc] init];
        [controller runModal];
        [controller release];
    }
}
