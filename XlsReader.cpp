#include "XlsReader.h"
#include "DataFrameType.h"

#include <iostream>
#include <vector>
#include <string>
#include <utility>    // for std::move

extern "C" {
#include <freexl.h>
}

DataFrame read_xls(const char* filepath, std::vector<std::string>& get_col_names) {

	//打开文件获取句柄
	const void* handle = nullptr;

	if (freexl_open(filepath, &handle) != FREEXL_OK)  //打开文件并判断是否成功打开
	{
		std::cerr << "Failed to open file." << std::endl;
		return  DataFrame();
	}

	freexl_select_active_worksheet(handle, 0); //选择第一个工作表



	//获取xls的行与列
	unsigned int rows = 0;
	unsigned short cols = 0;
	freexl_worksheet_dimensions(handle, &rows, &cols);



	if (rows < 2 || cols < 2) { // 至少要有表头 + 一行数据 + 日期列 + 一个数值列
		freexl_close(handle);
		std::cerr << "File is empty or has no data." << std::endl;
		return DataFrame();
	}

	// 获取列名,跳过第一行
	std::vector<std::string> col_names;
	col_names.reserve(cols - 1);
	for (unsigned int c = 1; c < cols; ++c) {
		FreeXL_CellValue cell;
		std::string name;
		if (freexl_get_cell_value(handle, 0, c, &cell) == FREEXL_OK &&
			(cell.type == FREEXL_CELL_TEXT || cell.type == FREEXL_CELL_SST_TEXT)) {
			name = cell.value.text_value;
		}
		else {
			name = "col_" + std::to_string(c); // 表头为空时的兜底列名
		}
		col_names.push_back(std::move(name));
	}
	get_col_names = col_names;


	//创建列向量
	std::vector<std::string> index;  //索引（日期）
	index.reserve(rows - 1);

	std::vector<std::vector<double>> data_cols(cols - 1); //数据列
	for (auto& col : data_cols) {
		col.reserve(rows - 1);
	}

	//遍历填充数据
	for (unsigned int r = 1; r < rows; ++r) {

		// 日期列（第 0 列）
		FreeXL_CellValue date_cell;
		std::string date_str;
		if (freexl_get_cell_value(handle, r, 0, &date_cell) == FREEXL_OK)
		{
			date_str = date_cell.value.text_value;
		}
		else {
			std::cerr << "Failed to read date cell at row " << r << "." << std::endl;
			return DataFrame();
		}
		index.push_back(std::move(date_str));


		// 数据列
		for (unsigned int c = 1; c < cols; ++c) {
			FreeXL_CellValue cell;
			double val = 0.0; // 空值或非数值默认填 0
			if (freexl_get_cell_value(handle, r, c, &cell) == FREEXL_OK) {
				if (cell.type == FREEXL_CELL_INT) {
					val = static_cast<double>(cell.value.int_value);
				}
				else if (cell.type == FREEXL_CELL_DOUBLE) {
					val = cell.value.double_value;
				}
				else {
					std::cerr << "Failed to read data cell at row " << r << ", col " << c << "." << std::endl;
					return DataFrame();
				}
			}
			data_cols[c - 1].push_back(val);
		}
	}

	//关闭句柄
	freexl_close(handle);

	//加载到 DataFrame
	DataFrame df;

	df.load_index(std::move(index));
	// 逐列追加数值数据。append_column 接受列名和 vector，
	// 列的类型在编译期确定为 double。
	for (std::size_t i = 0; i < col_names.size(); ++i) {
		df.load_column(col_names[i].c_str(), std::move(data_cols[i]));
	}
	return df;

}


//测试代码
void test_read_xls() {
	std::vector<std::string> col_names;
	DataFrame df = read_xls(R"(C:\Users\Administrator\Desktop\QuantTestProject\QuantTestProject1\data.xls)",col_names);
	if (!df.empty()) {
		const auto shape = df.shape();
		std::cout << "Data loaded successfully. Row:" << shape.first<< " Col:" << shape.second << std::endl;

		hmdf::WriteParams<> params;
		params.precision = 15;
		params.max_recs = 10;
		df.write<std::ostream, double>(std::cout, hmdf::io_format::csv, params);


		////输出列名
        std::cout << "Col Names: ";
		for (size_t i = 0; i < col_names.size(); ++i) {
			if (i > 0) std::cout << ", ";
			std::cout << col_names[i];
		}
		std::cout << '\n';
		
	}
	else {
		std::cout << "Failed to load data." << std::endl;
	}
}

