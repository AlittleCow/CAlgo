#pragma once

#ifndef UTILS_H
#define UTILS_H

#include "DataFrameType.h"
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <utility>  

//对DataFrame类型的矩阵做差分，用0填充
DataFrame diff(int step, const DataFrame& origin_df, std::vector<std::string>& col_names);

//DataFrame的某一列做平均值
double df_mean(const std::vector<double>& col, std::size_t r_start, std::size_t r_end);


//DataFrame的某一列求标准差（除n-1）
double df_stdv(const std::vector<double>& col, std::size_t r_start, std::size_t r_end);


//DataFrame滚动求和 
DataFrame roll_sum(int roll_step, const DataFrame& origin_df, const std::vector<std::string>& col_names);


//从DataFrame中取出某一行
std::vector<double> df_iloc(int index, const DataFrame& df);


//改变DataFrame中某一行的值
void df_modify(int index,DataFrame& df, std::vector<double> values);


//两个DataFrame相乘得到相同形状的DataFrame
DataFrame df_multiply(const DataFrame& df1, const DataFrame& df2 , std::vector<std::string> col_names);


//DataFrame按行求和得到vector
std::vector<double> df_row_sum(const DataFrame& df);

//从vector到Matrix
Matrix vector_to_matrix(const std::vector<double>& vec);


//返回目标函数所需的参数
DivOptData get_div_data(const DataFrame& df, bool ewm, const std::vector<std::string>& names, int window);
MvoOptData get_mvo_data(const DataFrame& df, bool ewm, const std::vector<std::string>& names, int& window, int& risk_averse);


#endif 
