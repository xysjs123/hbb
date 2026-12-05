#pragma once
#include "Role.h"
#include <string>
#include <utility>

class UserAccount
{
    private:
        int userld;
        std::string username;
        std::string password;
        Role role;
        bool enable;

    public:
        UserAccount(
            int id,
            std::string name,
            std::string password,
            Role role,
            bool status = true
        )

            :userld(id),
            username(name),
            password(password),
            role(role),
            enable(status)
        {}

        int get_userid() const
        {
            return userld;
        }

        std::string get_username() const
        {
            return username;
        }

        std::string get_password() const
        {
            return password;
        }

        Role get_role() const
        {
            return role;
        }

        void setEnable(bool status)
        {
            enable = status;
        }
};

