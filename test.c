extern void write();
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
int main()
{
	char* hellomsg;
	hellomsg = "Hello, World!\n";
	write(1, hellomsg, strlen(hellomsg));
	return 1337;
}
