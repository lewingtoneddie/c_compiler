extern void write();
int main()
{
char hellomsg[14];
hellomsg[0] = 'H';
hellomsg[1] = 'e';
hellomsg[2] = 'l';
hellomsg[3] = 'l';
hellomsg[4] = 'o';
hellomsg[5] = ',';
hellomsg[6] = ' ';
hellomsg[7] = 'W';
hellomsg[8] = 'o';
hellomsg[9] = 'r';
hellomsg[10] = 'l';
hellomsg[11] = 'd';
hellomsg[12] = '!';
hellomsg[13] = 10;
write(1, hellomsg, 14);
return 1337;
}
