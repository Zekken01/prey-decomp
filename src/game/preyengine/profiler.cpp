#include "../idlib/precompiled.h"
#pragma hdrstop

#include "profiler.h"

#if INGAME_PROFILER_ENABLED

/*
===============================================================================

	HUMANHEAD: in-game profiler

	Times named stretches of code over the last 128 frames, either as a
	hierarchy to walk through or by category, and shows them in
	guis/profiler.gui. Written from the Windows binary.

===============================================================================
*/

static idCVar prof_range( "prof_range", "100", CVAR_FLOAT, "range of profiler graph" );
static idCVar g_profiler( "g_profiler", "0", CVAR_INTEGER, "in-game profiler, 2=interactive, 1=display only" );

const int	PROFILER_NUM_FRAMES			= 128;		// history, and the graph's width
const int	PROFILER_GRAPH_HEIGHT		= 256;
const int	PROFILER_MAX_TIMINGS		= 100;
const int	PROFILER_MAX_KEYS			= 16;		// lines in the gui's legend
const int	PROFILER_NUM_COLORS			= 7;

/*
===============================================================================

	hhTree

	Tree of values, kept in a list. Nodes are never given back, only marked
	unused, so a node keeps its index when the same value is added again.

===============================================================================
*/

template< class type >
struct hhTreeNode {
	bool		used;
	type		data;
	int			parent;
	int			child;
	int			next;
				hhTreeNode( void ) {}
				hhTreeNode( bool _used, type _data, int _parent, int _child, int _next ) {
					used = _used;
					data = _data;
					parent = _parent;
					child = _child;
					next = _next;
				}
};

template< class type >
class hhTree : public idList< hhTreeNode<type> > {
public:
				hhTree( void );

	bool		IsValid( int node ) const;
	int			FindNode( type data );
	int			AddNode( int parent, type data );
	void		ClearNodes( void );
	__forceinline bool	HasParent( int node ) { return IsValid( list[node].parent ); }
	bool		HasChild( int node ) { return IsValid( list[node].child ); }
	bool		HasNext( int node ) { return IsValid( list[node].next ); }
	type		Data( int node ) { return list[node].data; }
	int			Parent( int node ) { return list[node].parent; }
	int			Child( int node ) { return list[node].child; }
	int			Next( int node ) { return list[node].next; }

private:
	int			AllocNode( void );
};

template< class type >
hhTree<type>::hhTree( void ) {
	AssureSize( 16, hhTreeNode<type>( false, 0, -1, -1, -1 ) );
}

template< class type >
ID_INLINE bool hhTree<type>::IsValid( int node ) const {
	return node >= 0 && list[node].used && node < num;
}

template< class type >
int hhTree<type>::FindNode( type data ) {
	for ( int i = 0; i < num; i++ ) {
		if ( list[i].used && list[i].data == data ) {
			return i;
		}
	}
	return -1;
}

template< class type >
int hhTree<type>::AllocNode( void ) {
	int i;
	int n = num;
	for ( i = 0; i < n; i++ ) {
		if ( !list[i].used ) {
			return i;
		}
	}
	SetNum( n + 1 );
	return n;
}

template< class type >
int hhTree<type>::AddNode( int parent, type data ) {
	int i;

	// take the node this value had before, if there is one
	for ( i = 0; i < num; i++ ) {
		if ( !list[i].used && list[i].data == data ) {
			break;
		}
	}
	if ( i == num ) {
		i = AllocNode();
	}
	list[i].used = true;
	list[i].data = data;
	list[i].parent = parent;
	list[i].child = -1;
	list[i].next = -1;

	if ( IsValid( parent ) && IsValid( list[parent].child ) ) {
		int sibling = list[parent].child;
		while ( IsValid( list[sibling].next ) ) {
			sibling = list[sibling].next;
		}
		list[sibling].next = i;
	} else if ( IsValid( parent ) ) {
		list[parent].child = i;
	}
	return i;
}

template< class type >
ID_INLINE void hhTree<type>::ClearNodes( void ) {
	for ( int i = 0; i < num; i++ ) {
		list[i].used = false;
	}
}

/*
===============================================================================

	hhProfilerLocal

===============================================================================
*/

class hhProfileTiming {
public:
	idTimer					timers[PROFILER_NUM_FRAMES];
	double					average;
	double					peak;

	void					Clear( void );
};

ID_INLINE void hhProfileTiming::Clear( void ) {
	for ( int i = 0; i < PROFILER_NUM_FRAMES; i++ ) {
		timers[i].Clear();
	}
	average = 0.0;
	peak = 0.0;
}

class hhProfilerLocal : public hhProfiler {
public:
							hhProfilerLocal( void );
							~hhProfilerLocal( void );

	virtual void			DrawGraph();
	virtual void			FrameBoundary();
	virtual void			SubmitFrameCommand( EProfCommand command );
	virtual bool			IsInteractive();
	virtual cinData_t		ImageForTime( const int milliseconds );

	virtual void			StartProfile( const char *timingName, bool AllowDuplicates );
	virtual void			StopProfile( const char *timingName );
	virtual void			StopProfile();

	virtual void			StartProfileCategory( const char *timingName, int mode );
	virtual void			StopProfileCategory( const char *timingName, int mode );
	virtual void			StopProfileCategory( int mode );

private:
	void					Init( void );
	void					ClearTimings( void );
	int						GetTiming( const char *timingName );
	dword					GetColor( int index );
	idVec4					GetColorVector( int index );
	void					FrameEvents( void );
	void					FrameCommand( void );
	void					StartInteractive( void );
	void					StopInteractive( void );
	void					TraverseOut( void );
	void					TraverseIn( int index );
	void					UpdateCategories( void );
	void					UpdateHierarchy( void );
	double					Milliseconds( int timing, int f ) { return timings[timing].timers[f].Milliseconds(); }

	bool					initialized;
	bool					capturing;
	bool					enabled;
	bool					interactive;
	bool					categories;			// by category, not as a hierarchy
	bool					smoothing;
	bool					milliseconds;		// or clock ticks
	int						frame;
	const idMaterial *		whiteMaterial;
	idUserInterface *		gui;
	EProfCommand			frameCommand;
	idStrList				names;
	int						shownParent;
	idList<int>				shown;				// timings in the gui
	hhProfileTiming			timings[PROFILER_MAX_TIMINGS];
	hhTree<int>				tree;
	int						currentNode;
	int						shownNode;
	hhStack<int>			running;
	idList<int>				frameTimings;		// timings used this frame, by category
	byte *					image;
	int						mode;
	int						modeMask;
};

hhProfilerLocal				profilerLocal;
hhProfiler *				profiler = &profilerLocal;

/*
================
hhProfilerLocal::hhProfilerLocal
================
*/
hhProfilerLocal::hhProfilerLocal( void ) {
	gui = NULL;
	image = NULL;
	mode = PROFMODE_NORMAL;
	modeMask = PROFMASK_NORMAL;
}

/*
================
hhProfilerLocal::IsInteractive
================
*/
bool hhProfilerLocal::IsInteractive() {
	return interactive;
}

/*
================
hhProfilerLocal::~hhProfilerLocal
================
*/
hhProfilerLocal::~hhProfilerLocal( void ) {
}

/*
================
hhProfilerLocal::Init
================
*/
void hhProfilerLocal::Init( void ) {
	frame = 0;
	ClearTimings();
	names.SetGranularity( 25 );
	running.Clear();
	frameTimings.Clear();
	categories = true;
	whiteMaterial = declManager->FindMaterial( "_white" );
	currentNode = shownNode = -1;
	capturing = true;
	milliseconds = true;
	smoothing = true;
	mode = PROFMODE_NORMAL;
	modeMask = PROFMASK_NORMAL;
	gui = uiManager->FindGui( "guis/profiler.gui", true, false, true );
	initialized = true;
}

/*
================
hhProfilerLocal::FrameBoundary
================
*/
void hhProfilerLocal::FrameBoundary() {
	int i;

	if ( !initialized ) {
		Init();
	}

	if ( !tree.IsValid( shownNode ) && tree.Num() > 0 ) {
		shownNode = 0;
	}

	// the async thread keeps its own time
	if ( enabled && categories && capturing && mode == PROFMODE_NORMAL ) {
		StartProfileCategory( "Async", PROFMASK_NORMAL );
		int timing = running.Top();
		StopProfileCategory( PROFMASK_NORMAL );
		timings[timing].timers[frame].SetCT( common->GetAsyncTime() );
	}

	FrameCommand();

	if ( enabled ) {
		if ( categories ) {
			UpdateCategories();
		} else {
			UpdateHierarchy();
		}
	}

	if ( capturing ) {
		frame = ( frame + 1 ) % PROFILER_NUM_FRAMES;
		currentNode = -1;
		tree.ClearNodes();
		running.Clear();
		frameTimings.Clear();
		for ( i = 0; i < PROFILER_MAX_TIMINGS; i++ ) {
			timings[i].timers[frame].Clear();
		}
	}
}

/*
================
hhProfilerLocal::GetTiming
================
*/
int hhProfilerLocal::GetTiming( const char *timingName ) {
	return names.AddUnique( timingName );
}

/*
================
hhProfilerLocal::DrawGraph
================
*/
void hhProfilerLocal::DrawGraph() {
	if ( !initialized ) {
		Init();
	}
	if ( enabled && shown.Num() > 0 ) {
		if ( gui ) {
			FrameEvents();
			gui->Redraw( com_frameTime );
		}
		if ( IsInteractive() ) {
			gui->DrawCursor();
		}
	}
}

/*
================
hhProfilerLocal::GetColorVector
================
*/
idVec4 hhProfilerLocal::GetColorVector( int index ) {
	int bits = index % PROFILER_NUM_COLORS + 1;
	idVec4 color;
	color.x = ( bits & 1 ) ? 1.0f : 0.0f;
	color.y = ( bits & 2 ) ? 1.0f : 0.0f;
	color.z = ( bits & 4 ) ? 1.0f : 0.0f;
	color.w = 1.0f;
	return color;
}

/*
================
hhProfilerLocal::ClearTimings
================
*/
void hhProfilerLocal::ClearTimings( void ) {
	for ( int i = 0; i < PROFILER_MAX_TIMINGS; i++ ) {
		for ( int j = 0; j < PROFILER_NUM_FRAMES; j++ ) {
			timings[i].timers[j].Clear();
		}
		timings[i].average = 0.0;
		timings[i].peak = 0.0;
	}
}

/*
================
hhProfilerLocal::SubmitFrameCommand
================
*/
void hhProfilerLocal::SubmitFrameCommand( EProfCommand command ) {
	frameCommand = command;
}

/*
================
hhProfilerLocal::GetColor
================
*/
dword hhProfilerLocal::GetColor( int index ) {
	int bits = index % PROFILER_NUM_COLORS + 1;
	dword color = 255;
	color = ( color << 8 ) + ( ( bits & 4 ) ? 255 : 0 );
	color = ( color << 8 ) + ( ( bits & 2 ) ? 255 : 0 );
	color = ( color << 8 ) + ( ( bits & 1 ) ? 255 : 0 );
	return color;
}

/*
================
hhProfilerLocal::FrameEvents

the mouse goes to the gui while the profiler is interactive
================
*/
void hhProfilerLocal::FrameEvents( void ) {
	static int lastX, lastY, lastButton;
	static bool lastDown;
	const char *cmd;
	sysEvent_t ev;
	int x, y, button;
	bool down;

	memset( &ev, 0, sizeof( ev ) );

	if ( interactive ) {
		usercmdGen->MouseState( &x, &y, &button, &down );

		if ( x != lastX || y != lastY ) {
			ev.evType = SE_MOUSE;
			ev.evValue = x - lastX;
			ev.evValue2 = y - lastY;
			cmd = gui->HandleEvent( &ev, com_frameTime );
			if ( cmd && cmd[0] ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, cmd );
			}
			lastX = x;
			lastY = y;
		}

		if ( button != lastButton || down != lastDown ) {
			ev.evType = SE_KEY;
			ev.evValue = button;
			ev.evValue2 = down;
			cmd = gui->HandleEvent( &ev, com_frameTime );
			if ( cmd && cmd[0] ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, cmd );
			}
			lastButton = button;
			lastDown = down;
		}
	}

	ev.evType = SE_NONE;
	cmd = gui->HandleEvent( &ev, com_frameTime );
	if ( cmd && cmd[0] ) {
		common->Printf( "frame event returned: '%s'\n", cmd );
	}
}

/*
================
hhProfilerLocal::StartProfile
================
*/
void hhProfilerLocal::StartProfile( const char *timingName, bool AllowDuplicates ) {
	if ( !enabled || categories || !capturing || !initialized ) {
		return;
	}
	int timing = GetTiming( timingName );
	running.Push( timing );
	if ( AllowDuplicates || tree.FindNode( timing ) == -1 ) {
		currentNode = tree.AddNode( currentNode, timing );
	}
	timings[timing].timers[frame].Start();
}

/*
================
hhProfilerLocal::StopProfile
================
*/
void hhProfilerLocal::StopProfile() {
	if ( !enabled || categories || !capturing || !initialized ) {
		return;
	}
	int timing = running.Pop();
	idTimer &timer = timings[timing].timers[frame];
	if ( timer.IsRunning() ) {
		if ( tree.HasParent( currentNode ) ) {
			currentNode = tree.Parent( currentNode );
		}
		timer.Stop();
	}
}

/*
================
hhProfilerLocal::StopProfile
================
*/
void hhProfilerLocal::StopProfile( const char *timingName ) {
	if ( !enabled || categories || !capturing || !initialized ) {
		return;
	}
	GetTiming( timingName );
	StopProfile();
}

/*
================
hhProfilerLocal::StartProfileCategory

the timing that was running waits until this one stops
================
*/
void hhProfilerLocal::StartProfileCategory( const char *timingName, int mode ) {
	if ( !enabled || !categories || !capturing || !initialized ) {
		return;
	}
	if ( !( modeMask & mode ) ) {
		return;
	}
	if ( running.Num() > 0 ) {
		int last = running.Top();
		if ( timings[last].timers[frame].IsRunning() ) {
			timings[last].timers[frame].Stop();
		}
	}
	int timing = GetTiming( timingName );
	running.Push( timing );
	if ( frameTimings.FindIndex( timing ) < 0 ) {
		frameTimings.Append( timing );
		if ( frameTimings.Num() >= PROFILER_MAX_TIMINGS ) {
			common->Warning( "Exceeded max timings" );
			return;
		}
	}
	timings[timing].timers[frame].Start();
}

/*
================
hhProfilerLocal::StopProfileCategory
================
*/
void hhProfilerLocal::StopProfileCategory( int mode ) {
	if ( !enabled || !categories || !capturing || !initialized ) {
		return;
	}
	if ( !( modeMask & mode ) ) {
		return;
	}
	int timing = running.Pop();
	idTimer &timer = timings[timing].timers[frame];
	if ( timer.IsRunning() ) {
		timer.Stop();
	}
	if ( running.Num() > 0 ) {
		timings[running.Top()].timers[frame].Start();
	}
}

/*
================
hhProfilerLocal::StopProfileCategory
================
*/
void hhProfilerLocal::StopProfileCategory( const char *timingName, int mode ) {
	if ( !enabled || !categories || !capturing || !initialized ) {
		return;
	}
	if ( !( modeMask & mode ) ) {
		return;
	}
	GetTiming( timingName );
	StopProfileCategory( mode );
}

/*
================
hhProfilerLocal::TraverseOut
================
*/
void hhProfilerLocal::TraverseOut( void ) {
	if ( categories ) {
		return;
	}
	if ( tree.HasParent( shownNode ) ) {
		shownNode = tree.Parent( shownNode );
	}
}

/*
================
hhProfilerLocal::TraverseIn

goes to one of the shown node's children, if that has children itself
================
*/
void hhProfilerLocal::TraverseIn( int index ) {
	if ( categories ) {
		return;
	}
	if ( tree.HasChild( shownNode ) ) {
		int node = tree.Child( shownNode );
		for ( int i = 0; i < index; i++ ) {
			if ( tree.HasNext( node ) ) {
				node = tree.Next( node );
			}
		}
		if ( tree.HasChild( node ) ) {
			shownNode = node;
		}
	}
}

ID_INLINE void hhProfilerLocal::StartInteractive( void ) {
	if ( !interactive ) {
		const char *cmd = gui->Activate( true, com_frameTime );
		cmdSystem->BufferCommandText( CMD_EXEC_NOW, cmd );
		interactive = true;
	}
}

/*
================
hhProfilerLocal::StopInteractive
================
*/
ID_INLINE void hhProfilerLocal::StopInteractive( void ) {
	if ( interactive ) {
		const char *cmd = gui->Activate( false, com_frameTime );
		cmdSystem->BufferCommandText( CMD_EXEC_NOW, cmd );
		interactive = false;
	}
}

/*
================
hhProfilerLocal::FrameCommand
================
*/
void hhProfilerLocal::FrameCommand( void ) {
	switch ( frameCommand ) {
	case PROFCOMMAND_TRAVERSEOUT:
		TraverseOut();
		break;
	case PROFCOMMAND_STARTCAPTURE:
		capturing = true;
		break;
	case PROFCOMMAND_STOPCAPTURE:
		capturing = false;
		break;
	case PROFCOMMAND_TOGGLECAPTURE:
		capturing ^= 1;
		break;
	case PROFCOMMAND_TOGGLEMODE:
		ClearTimings();
		capturing = true;
		mode = ( mode + 1 ) % PROFMODE_NUM_MODES;
		modeMask = 1 << mode;
		break;
	case PROFCOMMAND_TOGGLEMS:
		milliseconds ^= 1;
		break;
	case PROFCOMMAND_TOGGLESMOOTHING:
		smoothing ^= 1;
		break;
	case PROFCOMMAND_RELEASE:
		g_profiler.SetInteger( 1 );
		break;
	case PROFCOMMAND_IN0:	TraverseIn( 0 );	break;
	case PROFCOMMAND_IN1:	TraverseIn( 1 );	break;
	case PROFCOMMAND_IN2:	TraverseIn( 2 );	break;
	case PROFCOMMAND_IN3:	TraverseIn( 3 );	break;
	case PROFCOMMAND_IN4:	TraverseIn( 4 );	break;
	case PROFCOMMAND_IN5:	TraverseIn( 5 );	break;
	case PROFCOMMAND_IN6:	TraverseIn( 6 );	break;
	case PROFCOMMAND_IN7:	TraverseIn( 7 );	break;
	case PROFCOMMAND_IN8:	TraverseIn( 8 );	break;
	case PROFCOMMAND_IN9:	TraverseIn( 9 );	break;
	case PROFCOMMAND_IN10:	TraverseIn( 10 );	break;
	case PROFCOMMAND_IN11:	TraverseIn( 11 );	break;
	case PROFCOMMAND_IN12:	TraverseIn( 12 );	break;
	case PROFCOMMAND_IN13:	TraverseIn( 13 );	break;
	case PROFCOMMAND_IN14:	TraverseIn( 14 );	break;
	}

	if ( g_profiler.IsModified() ) {
		g_profiler.ClearModified();
		switch ( g_profiler.GetInteger() ) {
		case 0:
			enabled = false;
			StopInteractive();
			break;
		case 1:
			enabled = true;
			StopInteractive();
			break;
		default:
			enabled = true;
			StartInteractive();
			break;
		}
	}

	frameCommand = PROFCOMMAND_NONE;
}

/*
================
hhProfilerLocal::UpdateCategories
================
*/
void hhProfilerLocal::UpdateCategories( void ) {
	int i;
	double total = 0.0;

	shown.Clear();
	for ( i = 0; i < frameTimings.Num(); i++ ) {
		shown.Append( frameTimings[i] );
	}
	shown.Sort();

	if ( !gui ) {
		return;
	}

	gui->SetStateInt( "isCapturing", capturing );
	gui->SetStateString( "parentname", "Total" );
	gui->SetStateInt( "buttons", interactive );
	switch ( mode ) {
	case PROFMODE_NORMAL:		gui->SetStateString( "catmode", "Normal" );		break;
	case PROFMODE_RENDERING:	gui->SetStateString( "catmode", "Rendering" );	break;
	case PROFMODE_AI:			gui->SetStateString( "catmode", "AI" );			break;
	case PROFMODE_PHYSICS:		gui->SetStateString( "catmode", "Physics" );	break;
	case PROFMODE_COMBAT:		gui->SetStateString( "catmode", "Combat" );		break;
	default:					gui->SetStateString( "catmode", "Unknown" );	break;
	}

	for ( i = 0; i < PROFILER_MAX_KEYS; i++ ) {
		gui->SetStateInt( va( "keyused%d", i ), 0 );
		gui->SetStateString( va( "keyname%d", i ), "" );
		gui->SetStateString( va( "keyms%d", i ), "" );
	}

	for ( i = 0; i < shown.Num(); i++ ) {
		int timing = shown[i];
		gui->SetStateInt( va( "keyused%d", i ), 1 );
		gui->SetStateString( va( "keyname%d", i ), names[timing] );
		double time;
		if ( milliseconds ) {
			double sample = Milliseconds( timing, frame );
			timings[timing].average = smoothing ? sample * ( 1.0 - 0.95 ) + timings[timing].average * 0.95 : sample;
			time = timings[timing].average;
			gui->SetStateString( va( "keyms%d", i ), va( "%6.3f", time ) );
		} else {
			double sample = timings[timing].timers[frame].ClockTicks();
			timings[timing].average = smoothing ? sample * ( 1.0 - 0.95 ) + timings[timing].average * 0.95 : sample;
			time = timings[timing].average;
			gui->SetStateInt( va( "keyms%d", i ), time );
		}
		total += time;

		idVec4 color = GetColorVector( i );
		gui->SetStateFloat( va( "Rkey%d", i ), color.x );
		gui->SetStateFloat( va( "Gkey%d", i ), color.y );
		gui->SetStateFloat( va( "Bkey%d", i ), color.z );
	}

	if ( milliseconds ) {
		gui->SetStateString( "parentms", va( "%6.3f", total ) );
	} else {
		gui->SetStateInt( "parentms", total );
	}
	gui->StateChanged( com_frameTime );
}

/*
================
hhProfilerLocal::UpdateHierarchy
================
*/
void hhProfilerLocal::UpdateHierarchy( void ) {
	int i;

	if ( !tree.IsValid( shownNode ) ) {
		return;
	}

	shownParent = tree[shownNode].data;
	shown.Clear();
	for ( int node = tree.Child( shownNode ); tree.IsValid( node ); node = tree.Next( node ) ) {
		int timing = tree.Data( node );
		shown.Append( timing );
	}

	if ( !gui ) {
		return;
	}

	gui->SetStateInt( "isCapturing", capturing );
	gui->SetStateString( "parentname", names[shownParent] );
	if ( milliseconds ) {
		gui->SetStateString( "parentms", va( "%6.3f", timings[shownParent].timers[frame].Milliseconds() ) );
	} else {
		gui->SetStateInt( "parentms", timings[shownParent].timers[frame].ClockTicks() );
	}
	gui->SetStateInt( "buttons", interactive );

	for ( i = 0; i < PROFILER_MAX_KEYS; i++ ) {
		gui->SetStateInt( va( "keyused%d", i ), 0 );
		gui->SetStateString( va( "keyname%d", i ), "" );
		gui->SetStateString( va( "keyms%d", i ), "" );
	}

	for ( i = 0; i < shown.Num(); i++ ) {
		int timing = shown[i];
		gui->SetStateInt( va( "keyused%d", i ), 1 );
		gui->SetStateString( va( "keyname%d", i ), names[timing] );
		double time;
		if ( milliseconds ) {
			double sample = Milliseconds( timing, frame );
			timings[timing].average = smoothing ? sample * ( 1.0 - 0.95 ) + timings[timing].average * 0.95 : sample;
			time = timings[timing].average;
			gui->SetStateString( va( "keyms%d", i ), va( "%6.3f", time ) );
		} else {
			double sample = timings[timing].timers[frame].ClockTicks();
			timings[timing].average = smoothing ? sample * ( 1.0 - 0.95 ) + timings[timing].average * 0.95 : sample;
			time = timings[timing].average;
			gui->SetStateInt( va( "keyms%d", i ), time );
		}

		idVec4 color = GetColorVector( i );
		gui->SetStateFloat( va( "Rkey%d", i ), color.x );
		gui->SetStateFloat( va( "Gkey%d", i ), color.y );
		gui->SetStateFloat( va( "Bkey%d", i ), color.z );
	}
}

/*
================
hhProfilerLocal::ImageForTime

the graph itself: a column per frame, the shown timings stacked up in it
================
*/
cinData_t hhProfilerLocal::ImageForTime( const int milliseconds ) {
	cinData_t cinData;

	if ( initialized && enabled && shown.Num() > 0 ) {
		if ( !image ) {
			image = (byte *)Mem_Alloc( PROFILER_NUM_FRAMES * PROFILER_GRAPH_HEIGHT * 4 );
		}
		memset( image, 0, PROFILER_NUM_FRAMES * PROFILER_GRAPH_HEIGHT * 4 );

		dword colors[PROFILER_NUM_COLORS];
		for ( int i = 0; i < PROFILER_NUM_COLORS; i++ ) {
			colors[i] = GetColor( i );
		}

		float scale = PROFILER_GRAPH_HEIGHT / prof_range.GetFloat();
		for ( int x = 0; x < PROFILER_NUM_FRAMES - 1; x++ ) {
			int f = ( frame + x + 1 ) % PROFILER_NUM_FRAMES;
			float y = 0.0f;
			for ( int i = 0; i < shown.Num(); i++ ) {
				float height = Milliseconds( shown[i], f ) * scale;
				if ( height > 0.5f ) {
					int h = height;
					int bottom = y;
					if ( bottom < PROFILER_GRAPH_HEIGHT - 1 ) {
						if ( bottom + h >= PROFILER_GRAPH_HEIGHT - 1 ) {
							h = PROFILER_GRAPH_HEIGHT - 1 - bottom;
						}
						dword color = colors[i % PROFILER_NUM_COLORS];
						for ( int j = 0; j < h; j++ ) {
							( (dword *)image )[( bottom + j ) * PROFILER_NUM_FRAMES + x] = color;
						}
						y += height;
					}
				}
			}
		}

		cinData.imageHeight = PROFILER_GRAPH_HEIGHT;
		cinData.imageWidth = PROFILER_NUM_FRAMES;
		cinData.image = image;
	} else {
		memset( &cinData, 0, sizeof( cinData ) );
	}
	return cinData;
}

#endif	// INGAME_PROFILER_ENABLED
