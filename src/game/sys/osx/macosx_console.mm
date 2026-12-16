/*
===========================================================================

HUMANHEAD: the Mac console window

Prey's Mac build shows the console in its own panel, loaded from the
"Console" nib. Written from the Mac binary; the file name is UNVERIFIED.

===========================================================================
*/

#define GL_GLEXT_LEGACY // AppKit.h include pulls in gl.h already
#import <AppKit/AppKit.h>

#include "../../idlib/precompiled.h"
#include "../posix/posix_public.h"

void IN_DeactivateMouse( void );

@interface ConsoleController : NSWindowController {
	IBOutlet NSTextView *	displayText;
	IBOutlet NSTextField *	inputText;
	IBOutlet NSPanel *		panel;

	BOOL					_quitOnClose;
	BOOL					_active;
	BOOL					_isDirty;
	NSMutableString *		text;
}
- (id)init;
- (void)dealloc;
- (void)awakeFromNib;
- (void)showConsole;
- (void)hideConsole;
- (void)setQuitOnClose:(BOOL)quit;
- (BOOL)isActive;
- (void)updateText;
- (void)appendText:(NSString *)str;
- (IBAction)quit:(id)sender;
- (IBAction)userInput:(id)sender;
- (void)windowWillClose:(NSNotification *)notification;
@end

ConsoleController *sController;	// HUMANHEAD: common symbol in the binary

@implementation ConsoleController

- (id)init {
	if ( self = [super init] ) {
		_quitOnClose = NO;
		_active = NO;
		_isDirty = NO;
		sController = self;
		text = [[NSMutableString alloc] init];
	}
	return self;
}

- (void)dealloc {
	[text release];
	[super dealloc];
}

- (void)awakeFromNib {
}

- (void)showConsole {
	if ( ![panel isVisible] ) {
		[panel center];
		[panel makeKeyAndOrderFront:self];
	}
	_active = YES;
}

- (void)hideConsole {
	if ( [panel isVisible] ) {
		[panel close];
	}
	_active = NO;
}

- (void)setQuitOnClose:(BOOL)quit {
	_quitOnClose = quit;
}

- (BOOL)isActive {
	return _active;
}

- (void)updateText {
	if ( _isDirty ) {
		[displayText setString:text];
		[displayText scrollRangeToVisible:NSMakeRange( [text length] - 1, 0 )];
		_isDirty = NO;
	}
}

- (void)appendText:(NSString *)str {
	[text appendString:str];

	// drop the first 3000 characters once the buffer passes 6000
	unsigned int length = [text length];
	if ( length > 6000 ) {
		NSMutableString *oldText = text;
		text = [[NSMutableString alloc] init];
		[text setString:[oldText substringWithRange:NSMakeRange( 3000, length - 3000 )]];
		[oldText release];
	}
	_isDirty = YES;
}

- (IBAction)quit:(id)sender {
	cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "quit\n" );
}

- (IBAction)userInput:(id)sender {
	if ( [[inputText stringValue] length] ) {
		char buffer[128];
		NSString *input = [inputText stringValue];
		[input getCString:buffer maxLength:127 range:NSMakeRange( 0, [[inputText stringValue] cStringLength] ) remainingRange:NULL];

		int length = strlen( buffer ) + 1;
		char *command = (char *)Mem_Alloc( length );
		strcpy( command, buffer );

		[self appendText:[NSString stringWithFormat:@"]%s\n", command]];
		Posix_QueEvent( SE_CONSOLE, 0, 0, length, command );
	}
	[inputText setStringValue:@""];
}

- (void)windowWillClose:(NSNotification *)notification {
}

@end

/*
==============
Sys_ShowConsole
==============
*/
void Sys_ShowConsole( int visLevel, bool quitOnClose ) {
	if ( !sController ) {
		[NSBundle loadNibNamed:@"Console" owner:NSApp];
		if ( !sController ) {
			return;
		}
	}

	IN_DeactivateMouse();
	[sController setQuitOnClose:quitOnClose];

	switch ( visLevel ) {
		case 0:
			[sController hideConsole];
			break;
		case 1:
			[sController showConsole];
			[NSApp activateIgnoringOtherApps:YES];
			break;
	}
}

/*
==============
Sys_UpdateConsole

Pumps a few events so the console panel works while the game is busy
==============
*/
void Sys_UpdateConsole( void ) {
	static const int max_events = 16;	// DECOMP: named constant in the binary's __literal4
	if ( !sController || ![sController isActive] ) {
		return;
	}

	[sController updateText];

	NSEvent *event;
	int count = 0;
	while ( ( event = [NSApp nextEventMatchingMask:NSAnyEventMask untilDate:[NSDate distantPast] inMode:NSDefaultRunLoopMode dequeue:YES] ) ) {
		[NSApp sendEvent:event];
		if ( ++count == max_events ) {
			break;
		}
	}
}

/*
==============
Sys_WriteConsoleText

Repeated "hitch" warnings are shown once
==============
*/
void Sys_WriteConsoleText( const char *msg ) {
	static bool sLastPrintWasHitch = false;

	if ( !sController || ![sController isActive] ) {
		return;
	}

	bool isHitch = ( strstr( msg, "hitch" ) != NULL );
	if ( !isHitch || !sLastPrintWasHitch ) {
		[sController appendText:[NSString stringWithCString:msg length:strlen( msg )]];
	}
	sLastPrintWasHitch = isHitch;
}
