#pragma once
#ifndef XLS_READER_H
#define XLS_READER_H

#include "DataFrameType.h"
#include <string>

// 从 xls 文件读取数据，返回 DataFrame
DataFrame read_xls(const char* filepath, std::vector<std::string>& get_col_names);  //因为DataFrame没有提供读取列名的方法，所以这里需要传递一个参数来获取列名

void test_read_xls();

#endif 