extern void write();

void putc(char c)
{
	write(1, &c, 1);
}

int strlen(char* str)
{
	int result;
	result = 0;
	while(*str)
	{
		result = result + 1;
		str = str + 1;
	}
	return result;
}

void __puts(char* s)
{
	write(1, s, strlen(s));
}
void puts(char* s)
{
	__puts(s);
	putc('\n');
}

void printf(char* fmt, ...)
{
	void** nextarg;
	nextarg = (void**)&((&fmt)[1]);
	while(*fmt)
	{
		if(*fmt == '%')
		{
			fmt = fmt + 1;
			if(*fmt == 's')
			{
				char* strArg;
				strArg = (char*)*nextarg;
				nextarg = &nextarg[1];
				__puts(strArg);
			}
		}
		else putc(*fmt);
		fmt = fmt + 1;
	}
}
