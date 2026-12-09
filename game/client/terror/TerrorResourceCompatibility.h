// Runtime compatibility for authored L4D schemes. Original resources are read only.
#ifndef TERROR_RESOURCE_COMPATIBILITY_H
#define TERROR_RESOURCE_COMPATIBILITY_H
#include "tier1/strtools.h"
#include <string>
#include <vector>
#include <cstring>
#include <cctype>
#include <cstdlib>

namespace TerrorResourceCompatibility
{
struct UIPlatformContext
{
	std::string language;
	bool wide;
	UIPlatformContext() : language( "english" ), wide( true ) {}
};
inline UIPlatformContext &UIContext()
{
	static UIPlatformContext context;
	return context;
}

inline bool PlatformSymbol( const std::string &symbol )
{
#ifdef _WIN32
	if ( symbol == "$WIN32WIDE" )
		return UIContext().wide;
	if ( symbol == "$WIN32" || symbol == "$WINDOWS" || symbol == "$PC" )
		return true;
	std::string language = "$" + UIContext().language;
	for ( size_t i = 0; i < language.size(); ++i )
		language[i] = (char)std::toupper( (unsigned char)language[i] );
	return symbol == language;
#elif defined( __APPLE__ )
	return symbol == "$WIN32" || symbol == "$OSX" || symbol == "$POSIX" || symbol == "$PC";
#else
	return symbol == "$WIN32" || symbol == "$LINUX" || symbol == "$POSIX" || symbol == "$PC";
#endif
}

class Condition
{
	const std::string &text;
	size_t at;
	bool valid;
	void Space()
	{
		while ( at < text.size() && V_isspace( (unsigned char)text[at] ) )
			++at;
	}

	bool Take( const char *token )
	{
		Space();
		const size_t n = std::strlen( token );
		if ( text.compare( at, n, token ) )
			return false;
		at += n;
		return true;
	}

	bool Atom( int depth )
	{
		if ( depth > 64 )
		{
			valid = false;
			return false;
		}
		if ( Take( "!" ) )
			return !Atom( depth + 1 );
		// Retail L4D1 uses [$!ENGLISH] as well as [!$ENGLISH].
		// Preserve the leading dollar when evaluating this legacy spelling.
		Space();
		if ( text.compare( at, 2, "$!" ) == 0 )
		{
			at += 2;
			const size_t begin = at;
			while ( at < text.size() && ( V_isalnum( (unsigned char)text[at] ) || text[at] == '_' ) )
				++at;
			if ( at == begin )
			{
				valid = false;
				return false;
			}
			return !PlatformSymbol( "$" + text.substr( begin, at - begin ) );
		}
		if ( Take( "(" ) )
		{
			const bool value = Or( depth + 1 );
			if ( !Take( ")" ) )
				valid = false;
			return value;
		}
		Space();
		const size_t begin = at;
		if ( at < text.size() && text[at] == '$' )
			++at;
		while ( at < text.size() && ( V_isalnum( (unsigned char)text[at] ) || text[at] == '_' ) )
			++at;
		if ( at == begin )
		{
			valid = false;
			return false;
		}

		return PlatformSymbol( text.substr( begin, at - begin ) );
	}

	bool And( int depth )
	{
		bool value = Atom( depth );
		while ( Take( "&&" ) )
		{
			const bool rhs = Atom( depth );
			value = value && rhs;
		}
		return value;
	}

	bool Or( int depth )
	{
		bool value = And( depth );
		while ( Take( "||" ) )
		{
			const bool rhs = And( depth );
			value = value || rhs;
		}
		return value;
	}

  public:
	explicit Condition( const std::string &input ) : text( input ), at( 0 ), valid( true ) {}
	bool Evaluate( bool &value )
	{
		const bool bracket = Take( "[" );
		value = Or( 0 );
		if ( bracket && !Take( "]" ) )
			valid = false;
		Space();
		return valid && at == text.size();
	}
};

struct Token
{
	std::string raw;
	bool condition;
	Token() : condition( false ) {}
};
class SchemeReader
{
	const std::string &text;
	size_t at;
	bool valid;
	Token Read()
	{
		Token token;
		for ( ;; )
		{
			while ( at < text.size() && V_isspace( (unsigned char)text[at] ) )
				++at;
			if ( !text.compare( at, 2, "//" ) )
			{
				while ( at < text.size() && text[at] != '\n' )
					++at;
				continue;
			}
			if ( !text.compare( at, 2, "/*" ) )
			{
				const size_t end = text.find( "*/", at + 2 );
				if ( end == std::string::npos )
				{
					valid = false;
					return token;
				}
				at = end + 2;
				continue;
			}
			break;
		}
		if ( at >= text.size() )
			return token;
		const size_t begin = at;
		const char first = text[at++];
		if ( first == '"' )
		{
			while ( at < text.size() )
			{
				const char c = text[at++];
				if ( c == '\\' && at < text.size() )
				{
					++at;
					continue;
				}
				if ( c == '"' )
				{
					token.raw = text.substr( begin, at - begin );
					return token;
				}
			}
			valid = false;
			return token;
		}
		if ( first == '[' )
		{
			while ( at < text.size() && text[at] != ']' )
				++at;
			if ( at == text.size() )
			{
				valid = false;
				return token;
			}
			++at;
			token.condition = true;
		}

		else if ( first != '{' && first != '}' )
		{
			while ( at < text.size() && !V_isspace( (unsigned char)text[at] ) && text[at] != '{' &&
			        text[at] != '}' && text[at] != '[' )
				++at;
		}
		token.raw = text.substr( begin, at - begin );
		return token;
	}

	bool Conditions( Token &token, bool &accepted )
	{
		while ( token.condition )
		{
			bool value = false;
			if ( !Condition( token.raw ).Evaluate( value ) )
				return false;
			accepted = accepted && value;
			token = Read();
		}
		return valid;
	}

	bool Fields( std::string &output, bool section, int depth )
	{
		if ( depth > 100 )
			return false;
		unsigned unnamed = 1;
		for ( ;; )
		{
			Token name = Read();
			if ( !valid )
				return false;
			if ( name.raw.empty() )
				return !section;
			if ( name.raw == "}" )
				return section;
			if ( name.condition )
				return false;
			bool accepted = true;
			Token value;
			if ( name.raw == "{" )
			{
				// TargetID and some border sections contain unnamed blocks.
				name.raw = "\"" + std::to_string( unnamed++ ) + "\"";
				value.raw = "{";
			}
			else
			{
				std::string number = name.raw;
				if ( number.size() > 1 && number[0] == '"' )
					number = number.substr( 1, number.size() - 2 );
				char *end = NULL;
				const unsigned long n = std::strtoul( number.c_str(), &end, 10 );
				if ( end && *end == 0 && n >= unnamed && n < 100000 )
					unnamed = (unsigned)n + 1;
				value = Read();
				if ( !Conditions( value, accepted ) || value.raw.empty() || value.raw == "}" )
					return false;
			}
			std::string content;
			if ( value.raw == "{" )
			{
				std::string children;
				if ( !Fields( children, true, depth + 1 ) )
					return false;
				content = "{\n" + children + "}\n";
			}
			else
				content = value.raw + "\n";
			const size_t saved = at;
			Token suffix = Read();
			if ( suffix.condition )
			{
				if ( !Conditions( suffix, accepted ) )
					return false;
				// Conditions reads one token beyond the last conditional. Rewind
				// to that token, including its whitespace/comments if necessary.
				at -= suffix.raw.size();
			}
			else
				at = saved;
			if ( accepted )
				output += name.raw + " " + content;
		}
	}

  public:
	explicit SchemeReader( const std::string &input ) : text( input ), at( 0 ), valid( true )
	{
		if ( text.size() >= 3 && (unsigned char)text[0] == 0xef && (unsigned char)text[1] == 0xbb &&
		     (unsigned char)text[2] == 0xbf )
			at = 3;
	}

	Token NextToken()
	{
		return Read();
	}

	bool Good() const
	{
		return valid;
	}

	size_t Position() const
	{
		return at;
	}

	bool Normalize( std::string &output )
	{
		output.clear();
		if ( text.size() > 32u * 1024u * 1024u )
			return false;
		return Fields( output, false, 0 ) && valid;
	}
};

// VFONT1 layout verified against ValveResourceFormat's ValveFont decoder:
// https://github.com/ValveResourceFormat/ValveResourceFormat/blob/master/ValveResourceFormat/ValveFont/ValveFont.cs
inline bool DecodeVFont( const unsigned char *input, size_t size, std::vector<unsigned char> &output )
{
	output.clear();
	if ( !input || size < 8 || std::memcmp( input + size - 6, "VFONT1", 6 ) )
		return false;
	const size_t salt = input[size - 7];
	if ( !salt || salt > size - 6 )
		return false;
	const size_t count = size - 6 - salt;
	if ( count < 4 )
		return false;
	unsigned char key = 167;
	for ( size_t i = count; i < size - 7; ++i )
		key ^= (unsigned char)( input[i] + 167 );
	output.resize( count );
	for ( size_t i = 0; i < count; ++i )
	{
		output[i] = input[i] ^ key;
		key = (unsigned char)( input[i] + 167 );
	}
	const unsigned char sfnt[] = { 0, 1, 0, 0 };
	if ( std::memcmp( &output[0], sfnt, 4 ) && std::memcmp( &output[0], "OTTO", 4 ) &&
	     std::memcmp( &output[0], "ttcf", 4 ) )
	{
		output.clear();
		return false;
	}
	return true;
}

inline unsigned Hash( const std::string &text )
{
	unsigned hash = 2166136261u;
	for ( size_t i = 0; i < text.size(); ++i )
		hash = ( hash ^ (unsigned char)text[i] ) * 16777619u;
	return hash;
}

// Retail material keys such as GPU<2?$depthblend are conditional overrides.
inline bool GPUConditionalKey( const std::string &name, int level, bool &enabled, std::string &key )
{
	const size_t question = name.find( '?' );
	if ( question == std::string::npos || question + 1 >= name.size() )
		return false;
	std::string predicate = name.substr( 0, question );
	for ( size_t i = 0; i < predicate.size(); ++i )
		predicate[i] = (char)std::toupper( (unsigned char)predicate[i] );
	if ( predicate.compare( 0, 3, "GPU" ) )
		return false;
	size_t at = 3;
	std::string op;
	while ( at < predicate.size() &&
	        ( predicate[at] == '<' || predicate[at] == '>' || predicate[at] == '=' || predicate[at] == '!' ) )
		op += predicate[at++];
	if ( at == predicate.size() )
		return false;
	for ( size_t i = at; i < predicate.size(); ++i )
		if ( !V_isdigit( (unsigned char)predicate[i] ) )
			return false;
	const int tier = std::atoi( predicate.c_str() + at );
	if ( op == "<" )
		enabled = level < tier;
	else if ( op == "<=" )
		enabled = level <= tier;
	else if ( op == ">" )
		enabled = level > tier;
	else if ( op == ">=" )
		enabled = level >= tier;
	else if ( op == "=" || op == "==" )
		enabled = level == tier;
	else if ( op == "!=" )
		enabled = level != tier;
	else
		return false;
	key = name.substr( question + 1 );
	return true;
}
}
#endif
