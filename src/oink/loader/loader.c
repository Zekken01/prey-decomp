/*
 * The __OINK loader: the small program SecuROM links in front of the
 * encrypted bundle. Csu's start code calls main() before any of the
 * engine's own initializers run. main() decrypts the bundle in place with
 * triple DES (des.c), links it from memory with dyld, and calls its
 * do_main(). If that returns 1 the engine's first static initializer,
 * which the protection tool moved aside, is put back and run; otherwise
 * the program exits with 99.
 *
 * The debug messages are kept scrambled (decode_string) and are never
 * printed: trace() only decodes them into a buffer. Decompiled from the
 * engine's __OINK segment; all names are ours.
 */
#define NULL 0

typedef struct __NSObjectFileImage *NSObjectFileImage;
typedef struct __NSModule *NSModule;
typedef struct __NSSymbol *NSSymbol;

int _dyld_func_lookup( const char *dyld_func_name, void *address );

void setkey( char *key, unsigned char kn[16][8] );
int desinit2( void *( *alloc )( unsigned long ), void ( *dealloc )( void * ) );
void desdone2( void ( *dealloc )( void * ) );
void des3_cbc( char *in, char *out, int len, unsigned char kn1[16][8], unsigned char kn2[16][8], unsigned char kn3[16][8], char *iv, int mode );

/* Patched in by the protection tool: where the encrypted bundle is, how long
 * it is, and the engine initializer it took out of __mod_init_func. */
int payload = 0x28d1000;
int payload_len = 0x1106f;
void **mod_init_func_pos = (void **)0x515cec;
void *mod_init_func_value = (void *)0x49547e;
void ( *mod_init_func )( void ) = (void ( * )( void ))0x49547e;

/* found by init_imports() */
void ( *p_BlockMove )( const void *src, void *dst, long n );
void ( *p_DisposePtr )( void *p );
void *p_FindSymbol;
void *p_GetMemFragment;
void ( *p_MakeDataExecutable )( void *base, unsigned long n );
void *( *p_NSAddressOfSymbol )( NSSymbol sym );
short ( *p_NSCreateObjectFileImageFromMemory )( void *address, unsigned long size, NSObjectFileImage *image );
NSModule ( *p_NSLinkModule )( NSObjectFileImage image, const char *name, unsigned long options );
NSSymbol ( *p_NSLookupSymbolInModule )( NSModule module, const char *name );
void *( *p_NewPtr )( unsigned long n );
void ( *p__Exit )( int status );

static char trace_buf[0x1000];

/* "MOD_INIT_FUNC_POS: %d" */
static const char s_mod_init_func_pos[] = "\025\000\000\000\002\013\033\026\007\007\035\013\031\023\033\015\034\017\037\034\151\032\005\101\144";

/* "MOD_INIT_FUNC_VALUE: %d" */
static const char s_mod_init_func_value[] = "\027\000\000\000\002\013\033\026\007\007\035\013\031\023\033\015\034\011\027\015\031\020\177\032\005\101\144";

/* "MOD_INIT_FUNC_CALL: %d" */
static const char s_mod_init_func_call[] = "\026\000\000\000\002\013\033\026\007\007\035\013\031\023\033\015\034\034\002\015\000\166\032\005\101\144";

/* "mod_init_func_pos reinitialized\n" */
static const char s_reinitialized[] = "\041\000\000\000\002\013\073\066\007\007\035\053\071\023\033\015\074\057\037\034\123\122\027\014\007\007\035\035\010\015\005\023\037\001\156\012\000";

/* "call mod_init_function\n" */
static const char s_call_mod_init[] = "\030\000\000\000\002\015\000\114\115\002\013\073\066\007\007\035\053\071\023\033\015\027\035\006\001\144\012\000";

/* "done" */
static const char s_done[] = "\004\000\000\000\013\001\013\145";

/* "starting\n" */
static const char s_starting[] = "\012\000\000\000\007\025\023\006\035\007\011\155\012\000";

/* " %02x \n" */
static const char s_keybyte[] = "\010\000\000\000\005\025\002\112\130\052\012\000";

/* "lenght: %d\n" */
static const char s_length[] = "\014\000\000\000\011\013\011\017\034\116\032\005\101\156\012\000";

/* "start encryption block: %08x\n" */
static const char s_block[] = "\036\000\000\000\007\025\023\006\124\105\013\015\021\013\011\004\035\006\001\116\102\016\003\014\010\121\032\005\025\010\100\162\012\000";

/* "from: %08x, to %08x\n" */
static const char s_from_to[] = "\025\000\000\000\024\035\002\127\032\005\025\010\100\124\014\124\033\117\005\025\010\100\162\012\000";

/* "start(plain): %08x\n" */
static const char s_start_plain[] = "\024\000\000\000\007\025\023\006\134\130\034\015\010\007\107\023\032\005\025\010\100\162\012\000";

/* "start: %08x\n" */
static const char s_start[] = "\015\000\000\000\007\025\023\006\116\032\005\025\010\100\162\012\000";

/* "%c " */
static const char s_char[] = "\003\000\000\000\106\103\040";

/* "\n" */
static const char s_newline[] = "\002\000\000\000\012\000";

/* "ret: %d\n" */
static const char s_ret[] = "\011\000\000\000\027\021\116\032\005\101\156\012\000";

/* Unscramble a message: an int length, then the bytes, each one stored
 * XORed with the next. Returns out, or the input if the length is bad. */
char *decode_string( const char *enc, char *out, int size )
{
	int i;
	int len;
	const char *src;
	int n;
	char buf[0x1000];

	src = enc + 4;
	len = *(int *)enc;
	if ( len > 0xfff || len < 0 ) {
		return (char *)enc;
	}
	for ( i = 0; i < sizeof( buf ); i++ ) {
		buf[i] = 0;
	}
	for ( i = 0; i < len; i++ ) {
		buf[i] = src[i];
	}
	for ( i = len - 2; i >= 0; i-- ) {
		buf[i] = buf[i] ^ buf[i + 1];
	}
	n = len + 1;
	if ( n > size ) {
		n = size;
	}
	for ( i = 0; i < n; i++ ) {
		out[i] = buf[i];
	}
	return out;
}

/* what was a debug printf: the message is decoded and dropped */
void trace( const char *msg )
{
	decode_string( msg, trace_buf, 0x1000 );
}

/* put back and run the engine initializer the protection moved aside */
int call_saved_mod_init( void )
{
	void ( *func )( void );

	trace( s_mod_init_func_pos );
	trace( s_mod_init_func_value );
	trace( s_mod_init_func_call );
	if ( mod_init_func_pos ) {
		*mod_init_func_pos = mod_init_func_value;
		trace( s_reinitialized );
	}
	if ( mod_init_func ) {
		func = mod_init_func;
		trace( s_call_mod_init );
		func();
	}
	trace( s_done );
	return 0;
}

/* what NSLookupSymbolInImage returns points at one of these */
struct nlist_symbol {
	int unknown0;
	int unknown4;
	void *address;
};

/* address of a symbol in an image, through NSLookupSymbolInImage */
void *lookup_symbol( void *image, struct nlist_symbol *( *lookup )( void *image, const char *name, int options ), const char *name )
{
	struct nlist_symbol *sym;

	sym = lookup( image, name, 0 );
	return sym ? sym->address : NULL;
}

/* find dyld's and Carbon's functions without the engine's import tables */
void init_imports( void )
{
	int ret;
	int unused;
	void *carbon;
	void *system;
	void *( *addImage )( const char *path, int options );
	struct nlist_symbol *( *lookupSymbolInImage )( void *image, const char *name, int options );
	int ( *isSymbolNameDefined )( const char *name );
	void ( *lookupAndBind )( const char *name, void **address, void **module );
	void *module;

	ret = _dyld_func_lookup( "__dyld_NSAddImage", &addImage );
	ret = _dyld_func_lookup( "__dyld_NSLookupSymbolInImage", &lookupSymbolInImage );
	ret = _dyld_func_lookup( "__dyld_NSIsSymbolNameDefined", &isSymbolNameDefined );
	ret = _dyld_func_lookup( "__dyld_lookup_and_bind", &lookupAndBind );
	ret = _dyld_func_lookup( "__dyld_NSLookupSymbolInModule", &p_NSLookupSymbolInModule );
	ret = _dyld_func_lookup( "__dyld_NSAddressOfSymbol", &p_NSAddressOfSymbol );

	system = addImage( "/System/Library/Frameworks/System.framework/System", 2 );
	p__Exit = lookup_symbol( system, lookupSymbolInImage, "__Exit" );
	carbon = addImage( "/System/Library/Frameworks/Carbon.framework/Carbon", 2 );
	p_GetMemFragment = lookup_symbol( carbon, lookupSymbolInImage, "_GetMemFragment" );
	p_MakeDataExecutable = lookup_symbol( carbon, lookupSymbolInImage, "_MakeDataExecutable" );
	p_NewPtr = lookup_symbol( carbon, lookupSymbolInImage, "_NewPtr" );
	p_BlockMove = lookup_symbol( carbon, lookupSymbolInImage, "_BlockMove" );
	p_DisposePtr = lookup_symbol( carbon, lookupSymbolInImage, "_DisposePtr" );
	p_FindSymbol = lookup_symbol( carbon, lookupSymbolInImage, "_FindSymbol" );
	lookupAndBind( "_NSCreateObjectFileImageFromMemory", (void **)&p_NSCreateObjectFileImageFromMemory, &module );
	lookupAndBind( "_NSLinkModule", (void **)&p_NSLinkModule, &module );
}

int main( void )
{
	int unused1;
	int unused2;
	int j;
	int result;
	short ret;
	int unused3;
	const char *name;
	NSModule module;
	NSSymbol sym;
	int ( *do_main )( char *arg );
	char *src;
	char *plain;
	int len;
	int i;
	NSObjectFileImage image;
	char iv[8];
	unsigned char kn3[16][8];
	unsigned char kn2[16][8];
	unsigned char kn1[16][8];

	init_imports();
	name = "testl";
	trace( s_starting );
	desinit2( p_NewPtr, p_DisposePtr );
	for ( i = 0; i < 8; i++ ) {
		iv[i] = 0;
	}
	setkey( (char *)( payload + payload_len + 0x21 ), kn3 );
	setkey( (char *)( payload + payload_len + 0x22 ), kn2 );
	setkey( (char *)( payload + payload_len + 0x23 ), kn1 );
	for ( i = 0; i < 8; i++ ) {
		trace( s_keybyte );
	}
	len = payload_len + 0x21;
	len -= len % 8;
	src = (char *)payload;
	trace( s_length );
	trace( s_block );
	trace( s_from_to );
	plain = p_NewPtr( len );
	trace( s_from_to );
	des3_cbc( src, plain, len, kn1, kn2, kn3, iv, 2 );
	p_BlockMove( plain, src, len );
	trace( s_start_plain );
	trace( s_start );
	p_DisposePtr( plain );
	desdone2( p_DisposePtr );
	for ( j = 0; j < 10; j++ ) {
		trace( s_char );
	}
	trace( s_newline );
	ret = p_NSCreateObjectFileImageFromMemory( (void *)payload, payload_len, &image );
	module = p_NSLinkModule( image, "testl", 2 );
	sym = p_NSLookupSymbolInModule( module, "_do_main" );
	do_main = p_NSAddressOfSymbol( sym );
	result = do_main( (char *)( payload + payload_len + 1 ) );
	trace( s_ret );
	if ( result == 1 ) {
		call_saved_mod_init();
	} else {
		p__Exit( 99 );
	}
	return 0;
}
