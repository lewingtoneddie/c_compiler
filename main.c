#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#define MAX_SIZE (1024 * 1024 * 8)
char* prog_base;
char* next_byte;
char* prog_max;
typedef struct
{
	char name[256];
	void* addr;
} label_t;
typedef struct
{
	char name[256];
	void* addr;
	int relative;
} labelref_t;
#define MAX_LABELS 1024
#define MAX_LABELREFS 1024
label_t labels[MAX_LABELS];
labelref_t labelrefs[MAX_LABELREFS];
int nextlabel = 0, nextlabelref = 0;
//#define PROG_BASE 0x400000
#define PROG_BASE 0x10000

#define MAX_STRINGS 1024
#define MAX_STRING_SIZE 1024

void writeByte(char c)
{
	if(next_byte > prog_max - 1)
	{
		printf("Program too big!\n");
		exit(1);
	}
	*next_byte++ = c;
}

void writeInt(int n)
{
	if(next_byte > prog_max - 4)
	{
		printf("Program too big!\n");
		exit(1);
	}
	*(uint32_t*)next_byte = n;
	next_byte += 4;
}

void writeShort(short n)
{
	if(next_byte > prog_max - 2)
	{
		printf("Program too big!\n");
		exit(1);
	}
	*(short*)next_byte = n;
	next_byte += 2;
}

void newLabel(const char* name)
{
	if(nextlabel >= MAX_LABELS)
	{
		printf("Too many labels!\n");
		exit(1);
	}
	strncpy(labels[nextlabel].name, name, sizeof(labels[nextlabel].name));
	labels[nextlabel].addr = next_byte;
	nextlabel++;
}

void writePtr(const char* name, int rel)
{
	if(next_byte > prog_max - 4)
	{
		printf("Program too big!\n");
		exit(1);
	}
	if(nextlabelref >= MAX_LABELS)
	{
		printf("Too many label references!\n");
		exit(1);
	}
	strncpy(labelrefs[nextlabelref].name, name, sizeof(labelrefs[nextlabelref].name));
	labelrefs[nextlabelref].addr = next_byte;
	labelrefs[nextlabelref].relative = rel;
	nextlabelref++;
	next_byte += 4;
}

void resolveLabels()
{
	//for(int i = 0; i < nextlabel; i++)
	//{
	//	printf("Label '%s' at %x\n", labels[i].name, (uint32_t)((char*)labels[i].addr - prog_base) + PROG_BASE);
	//}
	for(int i = 0; i < nextlabelref; i++)
	{
		//printf("Resolving labelref: '%s' at %x\n", labelrefs[i].name, (uint32_t)((char*)labelrefs[i].addr - prog_base) + PROG_BASE);
		for(int j = 0; j < nextlabel; j++)
		{
			if(!strcmp(labelrefs[i].name, labels[j].name))
			{
				//printf("Resolved to %x\n", (uint32_t)((char*)(labels[j].addr) - prog_base) + PROG_BASE);
				if(labelrefs[i].relative) *(uint32_t*)(labelrefs[i].addr) = (uint32_t)(labels[j].addr - (labelrefs[i].addr + 4));
				else *(uint32_t*)(labelrefs[i].addr) = (uint32_t)((char*)(labels[j].addr) - prog_base) + PROG_BASE;
				goto finishlabel;
			}
		}
		printf("Label not found: %s\n", labelrefs[i].name);
		exit(1);
		finishlabel:;
	}
}

typedef struct
{
	char magic[4]; // 7F, 'E', 'L', 'F'
	char bits; // *32bit (used) = 1, 64bit (not used) = 2
	char endian; // 1 = little endian (used), 2 = big endian (not used)
	char version; // Current: 1
	char abi; // 0
	char unused[8];
	uint16_t type; // 1 = relocatable, 2 = executable (used), 3 = shared, 4 = core
	uint16_t cpu; // x86 = 3
	uint32_t version2; // 1
	uint32_t entryPoint;
	uint32_t progHeaderTable;
	uint32_t sectionHeaderTable;
	uint32_t flags;
	uint16_t headerSize;
	uint16_t progHeaderEntrySize;
	uint16_t progHeaderEntryCount;
	uint16_t sectionHeaderEntrySize;
	uint16_t sectionHeaderEntryCount;
	uint16_t sectIdxSectHdrStrTable;
} __attribute__((packed)) elfheader_t;

typedef struct
{
	uint32_t segtype;
	uint32_t fileOffset;
	uint32_t virtualAddr;
	uint32_t reserved;
	uint32_t fileSize;
	uint32_t virtualSize;
	uint32_t flags;
	uint32_t alignment;
} __attribute__((packed)) proghdr_t;

#define TOK_ID 0
#define TOK_INTCONST 1
#define TOK_INT 2
#define TOK_LPAREN 3
#define TOK_RPAREN 4
#define TOK_COMMA 5
#define TOK_LBRACE 6
#define TOK_RBRACE 7
#define TOK_RETURN 8
#define TOK_CHAR 9
#define TOK_SHORT 10
#define TOK_EQUAL 11
#define TOK_SEMICOLON 12
#define TOK_UNSIGNED 13
#define TOK_PLUS 14
#define TOK_MINUS 15
#define TOK_AND 16
#define TOK_STAR 17
#define TOK_EOF 18
#define TOK_LSBRACKET 19
#define TOK_RSBRACKET 20
#define TOK_EXTERN 21
#define TOK_VOID 22
#define TOK_BOOLEQUAL 23
#define TOK_STRING 24
#define TOK_WHILE 25
#define TOK_IF 26
#define TOK_ELLIPSIS 27
#define TOK_DOT 28
#define TOK_ELSE 29

#define MAX_TYPE_LEN 64
#define MAX_DECLS 256
//Typeinfo:
//  i: 32 bit integer
//  I: 32 bit unsigned integer
//  w: 16 bit short
//  W: 16 bit unsigned short
//  c: 8 bit char
//  C: 8 bit unsigned char
//  *X: pointer to X
//  [X]Y: array of X Ys
//  v: void
#define MAX_INDICES 8
#define MAX_FUNCARGS 16

FILE* srcFile;
const char* srcName = "";
char srcChar = '\0';
int lineNum;
int charNum;
char* srcText;
int srcIndex;
int instr = 0;
int isescaped = 0;
#define synError(fmt, ...) do {printf("[%s:%d:%d] " fmt, srcName, lineNum, charNum __VA_OPT__(,) __VA_ARGS__); exit(1);} while(0)
void nextChar()
{
	/*
	srcChar = fgetc(srcFile);
	charNum++;
	if(srcChar == '\n')
	{
		charNum = 1;
		lineNum++;
	}
	if(feof(srcFile)) srcChar = 4;
	*/
	isescaped = srcChar == '\\';
	srcChar = *srcText++;
	charNum++;
	if(srcChar == '\n')
	{
		charNum = 1;
		lineNum++;
	}
	if(srcChar == 0)
	{
		srcText--;
		srcChar = 4;
	}
	if(srcChar == '"') instr = !instr;
	if(!instr)
	{
		if(srcChar == '/' && *srcText == '/')
		{
			while(*srcText && srcText != '\n')
			{
				srcText++;
			}
			nextChar();
		}
		else if(srcChar == '/' && *srcText == '*')
		{
			while(*srcText && !(*srcText == '*' && srcText[1] == '/'))
			{
				charNum++;
				if(*srcText == '\n')
				{
					charNum = 1;
					lineNum++;
				}
				srcText++;
			}
			if(!*srcText)
			{
				synError("Comment not closed!");
			}
			charNum += 2;
			srcText += 2;
			nextChar();
		}
	}
}
#define MAX_TOK_SIZE 1024
char tokContent[MAX_TOK_SIZE] = {0};
int tokInt = 0;
int tokType = 0;
int tokIsType = 0;
int tokTypeSize = 0;
int tokTypeInt = 0;
void addCharToTok()
{
	int len = strlen(tokContent);
	if(len >= MAX_TOK_SIZE - 1) return;
	tokContent[len] = srcChar;
	tokContent[len + 1] = '\0';
	nextChar();
}
void addXCharToTok(char c)
{
	int len = strlen(tokContent);
	if(len >= MAX_TOK_SIZE - 1) return;
	tokContent[len] = c;
	tokContent[len + 1] = '\0';
}
void nextTok()
{
	tokContent[0] = '\0';
	tokInt = 0;
	tokIsType = 0;
	tokTypeInt = 0;
	while(srcChar == '\n' || srcChar == '\r' || srcChar == '\t' || srcChar == ' ') nextChar();
	if(srcChar >= '0' && srcChar <= '9')
	{
		while(isalnum(srcChar)) addCharToTok();
		//printf("%s\n", tokContent);
		if(tokContent[1] == 'x')
		{
			for(int i = 2; i < strlen(tokContent); i++)
			{
				if(tokContent[i] >= '0' && tokContent[i] <= '9') tokInt = tokInt * 16 + (tokContent[i] - '0');
				else if(tokContent[i] >= 'A' && tokContent[i] <= 'F') tokInt = tokInt * 16 + (tokContent[i] - 'A');
				else if(tokContent[i] >= 'a' && tokContent[i] <= 'f') tokInt = tokInt * 16 + (tokContent[i] - 'a');
				else synError("Invalid hex constant");
			}
		}
		else if(tokContent[1] == 'b')
		{
			for(int i = 2; i < strlen(tokContent); i++)
			{
				tokInt = tokInt * 2;
				if(tokContent[i] == '1') tokInt++;
				else if(tokContent[i] != '0') synError("Invalid binary constant");
			}
		}
		else
		{
			for(int i = 0; i < strlen(tokContent); i++)
			{
				if(tokContent[i] >= '0' && tokContent[i] <= '9') tokInt = tokInt * 10 + (tokContent[i] - '0');
				else synError("Invalid integer constant");
			}
			//printf("%s = %d\n", tokContent, tokInt);
		}
		tokType = TOK_INTCONST;
		return;
	}
	else if(isalpha(srcChar))
	{
		while(isalnum(srcChar) || srcChar == '_') addCharToTok();
		tokType = TOK_ID;
		if(!strcmp(tokContent, "return")) tokType = TOK_RETURN;
		if(!strcmp(tokContent, "int")) {tokType = TOK_INT; tokIsType = 1; tokTypeSize = 4; tokTypeInt = 1;}
		if(!strcmp(tokContent, "long")) {tokType = TOK_INT; tokIsType = 1; tokTypeSize = 4; tokTypeInt = 1;}
		if(!strcmp(tokContent, "short")) {tokType = TOK_CHAR; tokIsType = 1; tokTypeSize = 2; tokTypeInt = 1;}
		if(!strcmp(tokContent, "char")) {tokType = TOK_CHAR; tokIsType = 1; tokTypeSize = 1; tokTypeInt = 1;}
		if(!strcmp(tokContent, "unsigned")) tokType = TOK_UNSIGNED;
		if(!strcmp(tokContent, "extern")) tokType = TOK_EXTERN;
		if(!strcmp(tokContent, "const")) {nextTok(); return;}
		if(!strcmp(tokContent, "void")) {tokType = TOK_VOID; tokIsType = 1;}
		if(!strcmp(tokContent, "if")) tokType = TOK_IF;
		if(!strcmp(tokContent, "while")) tokType = TOK_WHILE;
		if(!strcmp(tokContent, "else")) tokType = TOK_ELSE;
		return;
	}
	#define CHARTOK(X, Y) else if(srcChar == X) do {tokType = Y; nextChar(); return;} while(0)
	CHARTOK(';', TOK_SEMICOLON);
	CHARTOK(',', TOK_COMMA);
	CHARTOK('{', TOK_LBRACE);
	CHARTOK('}', TOK_RBRACE);
	CHARTOK('(', TOK_LPAREN);
	CHARTOK(')', TOK_RPAREN);
	CHARTOK('+', TOK_PLUS);
	CHARTOK('-', TOK_MINUS);
	CHARTOK('&', TOK_AND);
	CHARTOK('*', TOK_STAR);
	CHARTOK(4, TOK_EOF);
	CHARTOK('[', TOK_LSBRACKET);
	CHARTOK(']', TOK_RSBRACKET);
	//CHARTOK('=', TOK_EQUAL);
	#undef CHARTOK
	if(srcChar == '.')
	{
		tokType = TOK_DOT;
		nextChar();
		if(srcChar == '.')
		{
			nextChar();
			if(srcChar == '.')
			{
				tokType = TOK_ELLIPSIS;
				nextChar();
			}
			else
			{
				synError("Unknown Token: '..'\n");
			}
		}
		return;
	}
	else if(srcChar == '=')
	{
		nextChar();
		if(srcChar == '=')
		{
			nextChar();
			tokType = TOK_BOOLEQUAL;
			return;
		}
		tokType = TOK_EQUAL;
		return;
	}
	else if(srcChar == '\'')
	{
		nextChar();
		if(srcChar == 4) synError("Expected character\n");
		tokInt = srcChar;
		nextChar();
		if(srcChar != '\'') synError("Expected \"'\"\n");
		nextChar();
		tokType = TOK_INTCONST;
		return;
	}
	else if(srcChar == '"')
	{
		nextChar();
		while(srcChar != '"')
		{
			if(srcChar == 4) synError("String not terminated\n");
			if(srcChar == '\\')
			{
				nextChar();
				switch(srcChar)
				{
					case 'n':
						addXCharToTok(10);
						break;
					case 'r':
						addXCharToTok(13);
						break;
					case 't':
						addXCharToTok(9);
						break;
					default:
						addXCharToTok(srcChar);
						break;
				}
				nextChar();
			}
			else
			{
				addCharToTok();
			}
		}
		nextChar();
		tokType = TOK_STRING;
		return;
	}
	else
	{
		synError("Invalid token\n");
	}
}

typedef struct
{
	char name[MAX_TOK_SIZE];
	char typeinfo[MAX_TYPE_LEN];
	int islocal;
	int localoffset;
	int force_eax;
	int force_ebx;
} decl_t;
decl_t decls[MAX_DECLS];
int numdecls = 0;
#define INT_TYPE(X) ((X)[0] == 'i' || (X)[0] == 'I' || (X)[0] == 'w' || (X)[0] == 'W' || (X)[0] == 'c' || (X)[0] == 'C')
#define PTR_TYPE(X) ((X)[0] == '*' || (X)[0] == '[')

void pushForward(char* str)
{
	//printf("'%s'", str);
	//printf("Old: '%s'\n", str);
	char* p = str + strlen(str);
	p[1] = '\0';
	while(p > str)
	{
		//printf("'%c' = '%c'\n", *p, *(p-1));
		*p = p[-1];
		p--;
	}
	//printf(" -> '%s'\n", str);
	//printf("New: '%s'\n", str);
}
void removeFirstChar(char* str)
{
	while(*str)
	{
		*str = str[1];
		str++;
	}
}

void parseMiniDecl(char* name, char* typeinfo)
{
	*typeinfo = '\0';
	char basetype = 0;
	int isUnsigned = 0;
	if(tokType == TOK_UNSIGNED)
	{
		isUnsigned = 1;
		nextTok();
	}
	switch(tokType)
	{
		case TOK_INT:
			basetype = isUnsigned ? 'I' : 'i';
			break;
		case TOK_SHORT:
			basetype = isUnsigned ? 'W' : 'w';
			break;
		case TOK_CHAR:
			basetype = isUnsigned ? 'C' : 'c';
			break;
		case TOK_VOID:
			if(isUnsigned) synError("unsigned void\n");
			basetype = 'v';
			break;
		default:
			synError("Invalid type\n");
	}
	nextTok();
	while(tokType == TOK_STAR)
	{
		if(strlen(typeinfo) + 1 >= MAX_TYPE_LEN - 1) synError("Too many pointers");
		strcat(typeinfo, "*");
		nextTok();
	}
	if(name)
	{
		if(tokType != TOK_ID) synError("Expected identifier\n");
		strcpy(name, tokContent);
		nextTok();
		while(tokType == TOK_LSBRACKET)
		{
			nextTok();
			if(tokType != TOK_RSBRACKET) synError("Expected ']'\n");
			nextTok();
			if(strlen(typeinfo) + 1 >= MAX_TYPE_LEN - 1) synError("Too many pointers");
			strcat(typeinfo, "*");
		}
	}
	int len = strlen(typeinfo);
	typeinfo[len] = basetype;
	typeinfo[len + 1] = '\0';
	//printf("parseMiniDecl() = '%s'\n", typeinfo);
}

decl_t funcargs[MAX_FUNCARGS];
int numfuncargs = 0;
uint32_t* nextlocaloffset = 0;
const char* funcName = 0;

decl_t* findDecl(const char* name)
{
	for(int i = numdecls - 1; i >= 0; i--)
	{
		if(!strcmp(decls[i].name, name)) return &decls[i];
	}
	return 0;
}

int getDataSize(char* typeinfo)
{
	switch(typeinfo[0])
	{
		case 'i':
		case 'I':
		case '*':
			return 4;
		case 'w':
		case 'W':
			return 2;
		case 'c':
		case 'C':
			return 1;
		case 'v':
			synError("Invalid use of void\n");
		case '[':
		{
			int elems = 0;
			typeinfo++;
			while(typeinfo[0] >= '0' && typeinfo[0] <= '9')
			{
				elems = elems * 10 + (typeinfo[0] - '0');
				typeinfo++;
			}
			return getDataSize(typeinfo + 1) * elems;
		}
	}
	return 0;
}

void modrmDecl(decl_t* decl, int reg)
{
	if(decl->force_eax)
	{
		writeByte(reg << 3);
		return;
	}
	if(decl->force_ebx)
	{
		writeByte((reg << 3) | 0b00000011);
		return;
	}
	if(decl->islocal)
	{
		writeByte(0b10000101 | (reg << 3));
		writeInt(decl->localoffset);
	}
	else
	{
		writeByte(0b00000101 | (reg << 3));
		writePtr(decl->name, 0);
	}
}

void loadDecl(decl_t* decl)
{
	//printf("loadDecl('%s')\n", decl->typeinfo);
	//writeByte(0x8D); //LEA EAX, [decl]
	//modrmDecl(decl, 3);
	switch(decl->typeinfo[0])
	{
		case 'i':
		case 'I':
		case '*':
		{
			writeByte(0x8B); //MOV EAX, [decl]
			modrmDecl(decl, 0);
			break;
		}
		case 'w':
		case 'W':
		{
			writeByte(0x8B); //MOV EAX, [decl]
			modrmDecl(decl, 0);
			writeByte(0x81); //AND EAX, 0xFFFF
			writeByte(0b11100000);
			writeInt(0xFFFF);
			break;
		}
		case 'c':
		case 'C':
		{
			writeByte(0x8B); //MOV EAX, [decl]
			modrmDecl(decl, 0);
			writeByte(0x81); //AND EAX, 0xFF
			writeByte(0b11100000);
			writeInt(0xFF);
			break;
		}
		case '[':
		case '(':
		{
			writeByte(0x8D); //LEA EAX, [decl]
			modrmDecl(decl, 0);
			break;
		}
		case 'v':
		{
			synError("Invalid use of void\n");
		}
	}
}

char valueType[MAX_TYPE_LEN];
int isLValue = 0;
decl_t lvalueDecl;

void deref()
{
	if(valueType[0] != '*' && valueType[0] != '[') synError("Attempted to dereference non-pointer type\n");
	if(valueType[0] == '*') removeFirstChar(valueType);
	else
	{
		removeFirstChar(valueType);
		while(valueType[0] != ']') removeFirstChar(valueType);
		removeFirstChar(valueType);
	}
	writeByte(0x89); //MOV EBX, EAX
	writeByte(0xC3);
	decl_t fakedecl = {0};
	fakedecl.force_eax = 1;
	strcpy(fakedecl.typeinfo, valueType);
	loadDecl(&fakedecl);
	isLValue = 1;
	memset(&lvalueDecl, 0, sizeof(lvalueDecl));
	lvalueDecl.force_ebx = 1;
}
void getref()
{
	switch(valueType[0])
	{
		case '[':
		case '(':
			break;
		case 'i':
		case 'I':
		case 'w':
		case 'W':
		case 'c':
		case 'C':
		case '*':
		{
			if(!isLValue) synError("Value is not an lvalue\n");
			writeByte(0x8D);
			modrmDecl(&lvalueDecl, 0);
			break;
		}
		case 'v': synError("Invalid use of void\n");
	}
	if(strlen(valueType) + 1 >= MAX_TYPE_LEN - 1) synError("Too many pointers\n");
	pushForward(valueType);
	valueType[0] = '*';
	isLValue = 0;
}

typedef struct
{
	char* strdata;
} strlit_t;
strlit_t strlits[MAX_STRINGS];
int numstrlits = 0;

void parseExpr();
void parseIndexExpr();
void parseTerm()
{
	switch(tokType)
	{
		case TOK_ID:
		{
			decl_t* var = findDecl(tokContent);
			if(!var) synError("Variable not found: %s\n", tokContent);
			nextTok();
			if(tokType == TOK_LPAREN)
			{
				int argcount = 0;
				nextTok();
				while(tokType != TOK_RPAREN)
				{
					parseExpr();
					//char argname[64];
					//sprintf(argname, "~arg%d", argcount);
					writeByte(0x50);
					argcount++;
					if(tokType == TOK_COMMA) {nextTok(); continue;}
					if(tokType != TOK_RPAREN) synError("Expected ')'\n");
				}
				nextTok();
				for(int i = 0; i < argcount; i++)
				{
					char lblname[64];
					sprintf(lblname, "~argswap%d", i);
					writeByte(0x8F);
					writeByte(0b00000101);
					writePtr(lblname, 0);
				}
				for(int i = 0; i < argcount; i++)
				{
					char lblname[64];
					sprintf(lblname, "~argswap%d", i);
					writeByte(0xFF);
					writeByte(0b00110101);
					writePtr(lblname, 0);
				}
				//printf("bruh %s\n", var->name);
				writeByte(0xE8); //CALL var->name
				writePtr(var->name, 1);
				writeByte(0x81); //ADD ESP, imm32
				writeByte(0b11000100);
				writeInt(argcount * 4);
				isLValue = 0;
			}
			else
			{
				//writeByte(0x8B); //MOV EAX, [var]
				//modrmDecl(var, 0);
				loadDecl(var);
				strcpy(valueType, var->typeinfo);
				isLValue = 1;
				memcpy(&lvalueDecl, var, sizeof(decl_t));
			}
			break;
		}
		case TOK_INTCONST:
		{
			writeByte(0xB8);
			writeInt(tokInt);
			strcpy(valueType, "i");
			isLValue = 0;
			nextTok();
			break;
		}
		case TOK_STAR:
		{
			nextTok();
			parseIndexExpr();
			deref();
			break;
		}
		case TOK_AND:
		{
			nextTok();
			parseIndexExpr();
			getref();
			break;
		}
		case TOK_LPAREN:
		{
			nextTok();
			if(tokIsType)
			{
				char casttype[MAX_TYPE_LEN];
				parseMiniDecl(0, casttype);
				if(tokType != TOK_RPAREN) synError("Expected ')'\n");
				nextTok();
				parseExpr();
				strcpy(valueType, casttype);
			}
			else
			{
				parseExpr();
				if(tokType != TOK_RPAREN) synError("Expected ')'\n");
				nextTok();
			}
			break;
		}
		case TOK_STRING:
		{
			//printf("parsing string\n");
			writeByte(0xB8);
			char lblname[1024];
			sprintf(lblname, "~str%d_%s", numstrlits, srcName);
			writePtr(lblname, 0);
			//strcpy(valueType, "*c");
			sprintf(valueType, "[%d]c", strlen(tokContent) + 1);
			isLValue = 0;
			char* strdata = (char*)malloc(MAX_STRING_SIZE + 1);
			strlits[numstrlits].strdata = strdata;
			strdata[MAX_STRING_SIZE] = 0;
			strncpy(strdata, tokContent, MAX_STRING_SIZE);
			numstrlits++;
			nextTok();
			break;
		}
		default: synError("Invalid expression\n");
	}
}
void parseIndexExpr()
{
	char indexType[MAX_TYPE_LEN];
	parseTerm();
	if(tokType == TOK_LSBRACKET)
	{
		strcpy(indexType, valueType);
		writeByte(0x50); //PUSH EAX
		//int size = getDataSize(valueType);
		int size;
		if(valueType[0] == '*') size = getDataSize(valueType + 1);
		else if(valueType[0] == '[') size = getDataSize(strchr(valueType, ']') + 1);
		else synError("Invalid pointer type\n");
		nextTok();
		parseExpr();
		if(tokType != TOK_RSBRACKET) synError("Expected ']'\n");
		nextTok();
		uint32_t tmp = 0x40000000;
		writeByte(0x31); //XOR ECX, ECX
		writeByte(0b11001001);
		while(tmp)
		{
			writeByte(0x01); //ADD ECX, ECX
			writeByte(0b11001001);
			if(size & tmp)
			{
				writeByte(0x01); //ADD ECX, EAX
				writeByte(0b11000001);
			}
			tmp = tmp >> 1;
		}
		writeByte(0x58); //POP EAX
		writeByte(0x01); //ADD EAX, ECX
		writeByte(0b11001000);
		strcpy(valueType, indexType);
		printf("Dereferencing '%s'\n", valueType);
		deref();
	}
}
void parseAddExpr()
{
	char firstType[MAX_TYPE_LEN];
	parseIndexExpr();
	strcpy(firstType, valueType);
	while(tokType == TOK_PLUS || tokType == TOK_MINUS)
	{
		if(tokType == TOK_PLUS)
		{
			nextTok();
			writeByte(0x50); //PUSH EAX
			parseIndexExpr();
			if(PTR_TYPE(firstType) && INT_TYPE(valueType))
			{
				int size = firstType[0] == '[' ? getDataSize(strchr(firstType, ']') + 1) : getDataSize(firstType + 1);
				writeByte(0x31); //XOR EDX, EDX
				writeByte(0xD2);
				for(int i = 0; i < size; i++)
				{
					writeByte(0x01); //ADD EDX, EAX
					writeByte(0xC2);
				}
				writeByte(0x89); //MOV EAX, EDX
				writeByte(0xD0);
				strcpy(valueType, firstType);
			}
			else if(strcmp(firstType, valueType)) synError("Addition between different types!");
			writeByte(0x59); //POP ECX
			writeByte(0x01); //ADD EAX, ECX
			writeByte(0b11001000);
		}
		else
		{
			nextTok();
			writeByte(0x50); //PUSH EAX
			parseIndexExpr();
			if(PTR_TYPE(firstType) && INT_TYPE(valueType))
			{
				int size = firstType[0] == '[' ? getDataSize(strchr(firstType, ']') + 1) : getDataSize(firstType + 1);
				writeByte(0x31); //XOR EDX, EDX
				writeByte(0xD2);
				for(int i = 0; i < size; i++)
				{
					writeByte(0x01); //ADD EDX, EAX
					writeByte(0xC2);
				}
				writeByte(0x89); //MOV EAX, EDX
				writeByte(0xD0);
				strcpy(valueType, firstType);
			}
			if(strcmp(firstType, valueType)) synError("Subtraction between different types!");
			writeByte(0x59); //POP ECX
			writeByte(0x29); //SUB EAX, ECX
			writeByte(0b11001000);
			writeByte(0xF7); //NEG EAX
			writeByte(0b11011000);
		}
		isLValue = 0;
	}
}
void parseBoolExpr()
{
	parseAddExpr();
	if(tokType == TOK_BOOLEQUAL)
	{
		nextTok();
		writeByte(0x50); //PUSH EAX
		parseAddExpr();
		writeByte(0x59); //POP ECX
		writeByte(0x39); //CMP EAX, ECX
		writeByte(0xc8);
		writeByte(0xb8); //MOV EAX, 0
		writeInt(0);
		writeByte(0x75); //JNZ +1
		writeByte(1);
		writeByte(0x40); //INC EAX
		strcpy(valueType, "i");
		isLValue = 0;
	}
}
void parseExpr()
{
	parseBoolExpr();
	if(tokType == TOK_EQUAL)
	{
		char destType[MAX_TYPE_LEN];
		strcpy(destType, valueType);
		getref();
		writeByte(0x50); //PUSH EAX
		nextTok();
		parseExpr();
		if(strcmp(destType, valueType) && !(INT_TYPE(destType) && INT_TYPE(valueType))) synError("Incompatible types '%s' and '%s'\n", destType, valueType);
		writeByte(0x59); //POP ECX
		switch(destType[0])
		{
			case 'i':
			case 'I':
			case '*':
			{
				writeByte(0x89); //MOV [ECX], EAX
				writeByte(0b00000001);
				break;
			}
			case 'w':
			case 'W':
			{
				writeByte(0x66);
				writeByte(0x89); //MOV [ECX], AX
				writeByte(0b00000001);
				break;
			}
			case 'c':
			case 'C':
			{
				writeByte(0x88); //MOV [ECX], AL
				writeByte(0b00000001);
				break;
			}
		}
	}
}
void parseBlock();
int nexttmplbl = 0;
void parseStmt()
{
	//printf("Line %d -> 0x%x\n", lineNum, next_byte - prog_base + PROG_BASE);
	//printf("Compiling line %d\n", lineNum);
	if(tokType == TOK_RETURN)
	{
		nextTok();
		if(tokType != TOK_SEMICOLON)
		{
			parseExpr();
		}
		if(tokType != TOK_SEMICOLON) synError("Expected ';'\n");
		nextTok();
		char retLabelName[MAX_TOK_SIZE+10];
		strcpy(retLabelName, funcName);
		strcat(retLabelName, "~ret");
		writeByte(0xE9);
		writePtr(retLabelName, 1);
		return;
	}
	if(tokType == TOK_LBRACE)
	{
		parseBlock();
		return;
	}
	if(tokType == TOK_IF)
	{
		char endlbl[1024];
		sprintf(endlbl, "~if%d~%s", nexttmplbl++, srcName);
		nextTok();
		if(tokType != TOK_LPAREN) synError("Expected '('\n");
		nextTok();
		parseExpr();
		writeByte(0x85); //TEST EAX, EAX
		writeByte(0b11000000);
		writeByte(0x0F); //JZ endlbl
		writeByte(0x84);
		writePtr(endlbl, 1);
		if(tokType != TOK_RPAREN) synError("Expected ')'\n");
		nextTok();
		parseStmt();
		if(tokType == TOK_ELSE)
		{
			char endlbl2[1024];
			sprintf(endlbl2, "~else%d~%s", nexttmplbl++, srcName);
			writeByte(0xE9); //JMP endlbl2
			writePtr(endlbl2, 1);
			newLabel(endlbl);
			nextTok();
			parseStmt();
			newLabel(endlbl2);
		}
		else
		{
			newLabel(endlbl);
		}
		return;
	}
	if(tokType == TOK_WHILE)
	{
		char startlbl[1024];
		sprintf(startlbl, "~if%d~%s", nexttmplbl++, srcName);
		char endlbl[1024];
		sprintf(endlbl, "~if%d~%s", nexttmplbl++, srcName);
		newLabel(startlbl);
		nextTok();
		if(tokType != TOK_LPAREN) synError("Expected '('\n");
		nextTok();
		parseExpr();
		writeByte(0x85); //TEST EAX, EAX
		writeByte(0b11000000);
		writeByte(0x0F); //JZ endlbl
		writeByte(0x84);
		writePtr(endlbl, 1);
		if(tokType != TOK_RPAREN) synError("Expected ')'\n");
		nextTok();
		parseStmt();
		writeByte(0xE9); //JMP startlbl
		writePtr(startlbl, 1);
		newLabel(endlbl);
		return;
	}
	parseExpr();
	if(tokType != TOK_SEMICOLON) synError("Expected ';'\n");
	nextTok();
}
void parseDecl();
void parseBlock()
{
	int localstart = numdecls;
	if(tokType != TOK_LBRACE) synError("Expected '{'\n");
	nextTok();
	while(tokIsType)
	{
		parseDecl();
	}
	while(tokType != TOK_RBRACE)
	{
		parseStmt();
	}
	nextTok();
	numdecls = localstart;
}

void parseFunction()
{
	int localstart = numdecls;
	writeByte(0x55); //PUSH EBP
	writeByte(0x89); //MOV EBP, ESP
	writeByte(0b11100101);
	writeByte(0x81); //ADD ESP, imm32
	writeByte(0b11000100);
	nextlocaloffset = (uint32_t*)next_byte;
	writeInt(0);
	for(int i = 0; i < numfuncargs; i++)
	{
		decls[numdecls].islocal = 1;
		decls[numdecls].localoffset = i * 4 + 8;
		strcpy(decls[numdecls].name, funcargs[i].name);
		strcpy(decls[numdecls].typeinfo, funcargs[i].typeinfo);
		numdecls++;
	}
	parseBlock();
	char retLabelName[MAX_TOK_SIZE+10];
	strcpy(retLabelName, funcName);
	strcat(retLabelName, "~ret");
	newLabel(retLabelName);
	//writeByte(0x89); //MOV EDX, EAX
	//writeByte(0b11010000);
	writeByte(0x89); //MOV ESP, EBP
	writeByte(0b11101100);
	writeByte(0x5D); //POP EBP
	writeByte(0xC3); //RET
	nextlocaloffset = 0;
	numdecls = localstart;
}

void parseDecl()
{
	//strcpy(decls[numdecls].typeinfo, "i");
	char basetypeinfo[MAX_TYPE_LEN];
	int isExtern = 0;
	if(tokType == TOK_EXTERN)
	{
		isExtern = 1;
		nextTok();
	}
	int isUnsigned = 0;
	if(tokType == TOK_UNSIGNED)
	{
		isUnsigned = 1;
		nextTok();
	}
	if(isUnsigned) strcpy(basetypeinfo, "I");
	else strcpy(basetypeinfo, "i");
	switch(tokType)
	{
		case TOK_INT:
			nextTok();
			break;
		case TOK_CHAR:
			if(isUnsigned) strcpy(basetypeinfo, "C");
			else strcpy(basetypeinfo, "c");
			nextTok();
			break;
		case TOK_SHORT:
			if(isUnsigned) strcpy(basetypeinfo, "W");
			else strcpy(basetypeinfo, "w");
			nextTok();
			break;
		case TOK_VOID:
			if(isUnsigned) synError("unsigned void\n");
			strcpy(basetypeinfo, "v");
			nextTok();
			break;
	}
	for(;;)
	{
		if(numdecls >= MAX_DECLS) synError("Too many decls\n");
		decls[numdecls].islocal = nextlocaloffset != 0;
		decls[numdecls].force_eax = 0;
		decls[numdecls].typeinfo[0] = '\0';
		while(tokType == TOK_STAR)
		{
			if(strlen(decls[numdecls].typeinfo) + 1 >= MAX_TYPE_LEN - 1) synError("Too many pointers\n");
			strcat(decls[numdecls].typeinfo, "*");
			nextTok();
		}
		if(strlen(decls[numdecls].typeinfo) + strlen(basetypeinfo) >= MAX_TYPE_LEN - 1) synError("Too many pointers\n");
		strcat(decls[numdecls].typeinfo, basetypeinfo);
		if(tokType != TOK_ID) synError("Expected identifier\n");
		strcpy(decls[numdecls].name, tokContent);
		nextTok();
		char indices[MAX_TYPE_LEN];
		indices[0] = '\0';
		if(tokType == TOK_LSBRACKET)
		{
			while(tokType == TOK_LSBRACKET)
			{
				char arrayIndex[16];
				nextTok();
				if(tokType != TOK_INTCONST) synError("Array must be a constant integer");
				sprintf(arrayIndex, "[%d]", tokInt);
				nextTok();
				if(tokType != TOK_RSBRACKET) synError("Missing ']'\n");
				nextTok();
				if(strlen(indices) + strlen(arrayIndex) >= MAX_TYPE_LEN - 1) synError("Too many array indices");
				strcat(indices, arrayIndex);
			}
			for(int i = 0; i < strlen(indices); i++) pushForward(decls[numdecls].typeinfo);
			memcpy(decls[numdecls].typeinfo, indices, strlen(indices));
		}
		else if(tokType == TOK_LPAREN)
		{
			nextTok();
			numfuncargs = 0;
			if(tokType != TOK_RPAREN)
			{
				for(;;)
				{
					//char argname[MAX_TOK_SIZE];
					//char argtype[MAX_TYPE_LEN];
					if(tokType == TOK_ELLIPSIS)
					{
						//tokType = TOK_RPAREN;
						nextTok();
						if(tokType != TOK_RPAREN) synError("Expected ')'");
						break;
					}
					if(numfuncargs >= MAX_FUNCARGS) synError("Too many function arguments\n");
					parseMiniDecl(funcargs[numfuncargs].name, funcargs[numfuncargs].typeinfo);
					numfuncargs++;
					if(tokType == TOK_RPAREN) break;
					if(tokType == TOK_COMMA) {nextTok(); continue;}
					synError("Expected ')'");
				}
			}
			nextTok();
			pushForward(decls[numdecls].typeinfo);
			decls[numdecls].typeinfo[0] = '(';
			if(tokType == TOK_LBRACE)
			{
				printf("Defining function %s\n", decls[numdecls].name);
				newLabel(decls[numdecls].name);
				funcName = decls[numdecls].name;
				numdecls++;
				parseFunction();
				funcName = 0;
				return;
			}
		}
		printf("Declared '%s' as '%s'\n", decls[numdecls].name, decls[numdecls].typeinfo);
		if(!isExtern && decls[numdecls].typeinfo[0] != '(')
		{
			int size = getDataSize(decls[numdecls].typeinfo);
			if(decls[numdecls].islocal)
			{
				*nextlocaloffset -= size;
				decls[numdecls].localoffset = *nextlocaloffset;
			}
			else
			{
				if(next_byte > prog_max - size) synError("Too large!\n");
				newLabel(decls[numdecls].name);
				next_byte += size;
			}
		}
		for(int i = 0; i < numdecls; i++)
		{
			if(!strcmp(decls[numdecls].name, decls[i].name)) synError("Redefinition of %s\n", decls[numdecls].name);
		}
		numdecls++;
		if(tokType != TOK_COMMA) break;
		nextTok();
	}
	if(tokType != TOK_SEMICOLON) synError("Expected ';'\n");
	nextTok();
}

void processFile(const char* fileName)
{
	printf("Compiling %s\n", fileName);
	srcFile = fopen(fileName, "r");
	if(!srcFile)
	{
		printf("Could not find %s\n", fileName);
		exit(3);
	}
	fseek(srcFile, 0, SEEK_END);
	int size = ftell(srcFile);
	fseek(srcFile, 0, SEEK_SET);
	srcText = malloc(size + 1);
	if(!srcText)
	{
		printf("Out of memory!\n");
		exit(3);
	}
	fread(srcText, size, 1, srcFile);
	fclose(srcFile);
	srcText[size] = '\0';
	char* oldSrcText = srcText;
	lineNum = 1;
	charNum = 1;
	srcName = fileName;
	numdecls = 0;
	numstrlits = 0;
	nexttmplbl = 0;
	srcChar = '\0';
	nextChar();
	nextTok();
	while(tokType != TOK_EOF) parseDecl();
	for(int i = 0; i < numstrlits; i++)
	{
		char lblname[1024];
		sprintf(lblname, "~str%d_%s", i, srcName);
		newLabel(lblname);
		for(int j = 0; j < strlen(strlits[i].strdata); j++)
		{
			writeByte(strlits[i].strdata[j]);
		}
		writeByte(0);
	}
	
	srcName = "";
	//fclose(srcFile);
	free(oldSrcText);
}
void makeProgram(int argc, char** argv, const char** outfile)
{
	writeByte(0xE8);
	writePtr("main", 1);
	writeByte(0x89);
	writeByte(0b11000011);
	writeByte(0xB8);
	writeInt(1);
	writeByte(0xCD);
	writeByte(0x80);
	for(int i = 1; i < argc; i++)
	{
		if(!strcmp(argv[i], "-o"))
		{
			i++;
			if(i >= argc)
			{
				printf("Invalid usage of -o\n");
				exit(2);
			}
			*outfile = argv[i];
		}
		else processFile(argv[i]);
	}
	processFile("stdlib.c");
	newLabel("write");
	writeByte(0x55); //PUSH EBP
	writeByte(0x89); //MOV EBP, ESP
	writeByte(0b11100101);
	writeByte(0xb8); //MOV EAX, sys_write (4)
	writeInt(4);
	writeByte(0x8b); //MOV EBX, [EBP + 8]
	writeByte(0b01011101);
	writeByte(8);
	writeByte(0x8b); //MOV ECX, [EBP + 12]
	writeByte(0b01001101);
	writeByte(12);
	writeByte(0x8b); //MOV EDX, [EBP + 16]
	writeByte(0b01010101);
	writeByte(16);
	writeByte(0xcd);
	writeByte(0x80);
	writeByte(0x89); //MOV ESP, EBP
	writeByte(0b11101100);
	writeByte(0x5D); //POP EBP
	writeByte(0xC3); //RET
	for(int i = 0; i < MAX_FUNCARGS; i++)
	{
		char lblname[64];
		sprintf(lblname, "~argswap%d", i);
		newLabel(lblname);
		writeInt(0);
	}
}

int main(int argc, char** argv)
{
	//printf("%d\n", sizeof(elfheader_t));
	//printf("%d\n", &((elfheader_t*)0)->flags);
	prog_base = next_byte = malloc(MAX_SIZE);
	memset(prog_base, 0, MAX_SIZE);
	prog_max = prog_base + MAX_SIZE;
	const char* outfile = "a.out";
	makeProgram(argc, argv, &outfile);
	resolveLabels();
	elfheader_t hdr;
	memset(&hdr, 0, sizeof(hdr));
	hdr.magic[0] = 127; hdr.magic[1] = 'E'; hdr.magic[2] = 'L'; hdr.magic[3] = 'F';
	hdr.bits = 1;
	hdr.endian = 1;
	hdr.version = 1;
	hdr.abi = 0;
	hdr.type = 2;
	hdr.cpu = 3;
	hdr.version2 = 1;
	hdr.entryPoint = 0;
	hdr.headerSize = sizeof(hdr);
	hdr.progHeaderTable = sizeof(hdr);
	hdr.progHeaderEntrySize = sizeof(proghdr_t);
	hdr.progHeaderEntryCount = 1;
	hdr.entryPoint = PROG_BASE;
	proghdr_t proghdr;
	memset(&proghdr, 0, sizeof(proghdr));
	proghdr.segtype = 1;
	proghdr.flags = 1+2+4;
	//proghdr.flags = 5;
	proghdr.fileOffset = 8192;
	proghdr.fileSize = (int)(next_byte - prog_base);
	proghdr.virtualAddr = PROG_BASE;
	proghdr.virtualSize = (proghdr.fileSize / 4096 + 1) * 4096;
	proghdr.alignment = 4096;
	proghdr.reserved = proghdr.virtualAddr;
	FILE* f = fopen(outfile, "wb");
	fwrite(&hdr, sizeof(hdr), 1, f);
	fwrite(&proghdr, sizeof(proghdr), 1, f);
	fseek(f, 8192, SEEK_SET);
	fwrite(prog_base, (int)(next_byte - prog_base), 1, f);
	fclose(f);
}
