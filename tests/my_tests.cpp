#include <processing.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <iostream>

TEST(MYTESTS, mytest1) {
    std::vector<std::optional<int>> input;
    std::vector<int> res;
    for (int i = 0; i < 124523; ++i) {
        if (i % 32 == 0) {
            input.push_back(std::nullopt);
        } else {
            input.push_back(i * 32 + i * i);
        }
        if (i % 32 != 0 && i * 3 + i * i % 2 != 0) {
            res.push_back(i * 32 + i * i);
        }
    }
    auto result = AsDataFlow(input) | DropNullopt() | Filter([](std::optional<int> i) { return *i * 3 + *i * *i % 2 != 0; }) | AsVector();
    ASSERT_THAT(result, testing::ElementsAreArray(res));
}

TEST(MYTESTS, mytest2) {
    const std::string s1 = "Two households, both alike in dignity,\n"
                           "In fair Verona, where we lay our scene,\n"
                           "From ancient grudge break to new mutiny,\n"
                           "Where civil blood makes civil hands unclean.\n"
                           "From forth the fatal loins of these two foes\n"
                           "A pair of star-cross'd lovers take their life;\n"
                           "Whole misadventured piteous overthrows\n"
                           "Do with their death bury their parents' strife.\n";
    std::vector<std::stringstream> input(1);
    input[0] << s1;
    auto result = AsDataFlow(input) | Split(",.;\" \n") | 
            Transform([](std::string token) { 
            std::transform(token.begin(), token.end(), token.begin(), [](char c){return std::tolower(c);});
            return token;
        }) |
        Filter([](const std::string& token) { return (bool) token.size(); }) |
        AsVector();
    const std::vector<std::string> ans = {"two",
        "households",
        "both",
        "alike",
        "in",
        "dignity",
        "in",
        "fair",
        "verona",
        "where",
        "we",
        "lay",
        "our",
        "scene",
        "from",
        "ancient",
        "grudge",
        "break",
        "to",
        "new",
        "mutiny",
        "where",
        "civil",
        "blood",
        "makes",
        "civil",
        "hands",
        "unclean",
        "from",
        "forth",
        "the",
        "fatal",
        "loins",
        "of",
        "these",
        "two",
        "foes",
        "a",
        "pair",
        "of",
        "star-cross'd",
        "lovers",
        "take",
        "their",
        "life",
        "whole",
        "misadventured",
        "piteous",
        "overthrows",
        "do",
        "with",
        "their",
        "death",
        "bury",
        "their",
        "parents'",
        "strife"};
    ASSERT_TRUE(result.size() == ans.size());
    for (int i = 0; i < result.size(); ++i) {
        ASSERT_TRUE(result[i] == ans[i]);
    }
}

TEST(MYTESTS, mytest3) {
    std::vector<int> input = {1, 2, 3, 4, 5, 777};
    std::stringstream file_emulator;
    auto result = AsDataFlow(input) | Transform([](int i) { return i * i; }) | Write(file_emulator, '|');
    ASSERT_EQ(file_emulator.str(), "1|4|9|16|25|603729|");
}

struct MyClass {
    std::string name;
    bool operator==(const MyClass& other) const = default;
};

std::expected<MyClass, std::string> ParseDepartment(const std::string& str) {
    if (str.empty()) {
        return std::unexpected("11");
    }
    if (str.contains(' ')) {
        return std::unexpected("22");
    }
    return MyClass{str};
}

TEST(MYTESTS, mytest4) {
    std::vector<std::stringstream> files(1);
    files[0] << "aabbabababababababbbbaaa a";

    auto [unexpected_flow, good_flow] = AsDataFlow(files) | Split("a") | Transform(ParseDepartment) | SplitExpected();

    std::stringstream unexpected_file;
    unexpected_flow | Write(unexpected_file, '.');

    auto expected_result = good_flow | AsVector();

    ASSERT_EQ(unexpected_file.str(), "11.11.11.11.22.");
    ASSERT_THAT(expected_result, testing::ElementsAre(MyClass{"bb"}, MyClass{"b"}, MyClass{"b"}, MyClass{"b"}, MyClass{"b"}, MyClass{"b"}, MyClass{"b"}, MyClass{"bbbb"}));
}