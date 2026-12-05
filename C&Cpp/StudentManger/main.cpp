#include "UserAccount.h"
#include <iostream>

using namespace std;

int main()
{
    UserAccount student(123,"why","123",Role::Student);
    cout << student.get_password() << endl;
    return 0;
}