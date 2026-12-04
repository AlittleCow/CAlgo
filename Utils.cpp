#include "Utils.h"


DataFrame diff(int step, const DataFrame& origin_df, std::vector<std::string>& col_names) {

	DataFrame df;

	auto& index = origin_df.get_index();
	df.load_index(index.begin(), index.end());


	for (const auto& col : col_names) {
		// 构造 DiffVisitor，step 对应差分阶数 periods
		// skipnan = false 保留 NaN（若需要后续填充为0）
		hmdf::DiffVisitor<double>diff_visit(step, false);

		// 通过 single_act_visit 对整列执行差分
		auto& diff_result = origin_df.single_act_visit<double>(col.c_str(), diff_visit).get_result();


		// 替换NaN为0.0
		std::replace_if(diff_result.begin(), diff_result.end(), [](double v) { return std::isnan(v); }, 0.0);


		// 将差分结果作为新列加载到 df 中，列名保持不变
		df.load_column(col.c_str(), diff_result);
	}

	return df;

}


double df_mean(const std::vector<double>& col, std::size_t r_start, std::size_t r_end) {
	double sum = 0;
	for (std::size_t r = r_start; r < r_end; r++) {
		sum += col[r];
	}
	double mean = sum / (r_end - r_start);
	return mean;
}


double df_stdv(const std::vector<double>& col, std::size_t r_start, std::size_t r_end) {

	double mean = df_mean(col, r_start, r_end);
	double acc = 0;
	for (std::size_t r = r_start; r < r_end; r++) {
		double d = col[r] - mean;
		acc += d * d;
	}
	double stdv = std::sqrt(acc / (r_end - r_start - 1));
	return stdv;

}


DataFrame roll_sum(int roll_step, const DataFrame& origin_df , const std::vector<std::string>& col_names){

	DataFrame df;
	const auto& index = origin_df.get_index();
	df.load_index(index.begin()+(roll_step - 1),index.end()); //每列前 roll_step-1个无法滚动求和


	const auto shape = origin_df.shape();
	const int r = shape.first;
	const int c = shape.second;

	std::vector<double> col;
	col.reserve(r-roll_step+1);  

	for (int i = 0 ; i < c; i++)   //遍历每一列
	{
		col.clear();
		const auto& origin_col = origin_df.get_column<double>(i);
		for (int j = roll_step - 1; j < r; j++)  
		{
			double elm = 0;
			for (int z = 0; z < roll_step; z++)
			{
				elm += origin_col[j - z];
			}
			col.push_back(elm);
		}
		df.load_column(col_names[i].c_str(), std::move(col));
	}
	return df;
}


std::vector<double> df_iloc(int index, const DataFrame& df) {

	const auto shape = df.shape();
	std::vector<double> row;
	row.reserve(shape.second);

	for (int i = 0; i < shape.second; i++)
	{
		row.push_back(df.get_column<double>(i)[index]);
	}

	return row;
}


void df_modify(int index, DataFrame& df, std::vector<double> values) {

	int c = values.size();
	for (int i = 0; i < c; i++)
	{
		auto& col = df.get_column<double>(i);
		col[index] = values[i];
	}

}


DataFrame df_multiply(const DataFrame& df1, const DataFrame& df2, std::vector<std::string> col_names) {

	DataFrame df;
	auto& index = df1.get_index();
	df.load_index(index.begin(), index.end());

	const int c = col_names.size();
	const int r = df.shape().first;

	for (int i = 0; i < c; i++)
	{
		std::vector<double> col(r);
		auto& col1 = df1.get_column<double>(i);
		auto& col2 = df2.get_column<double>(i);
		for (int j = 0; j < r; j++)
		{
			col[j] = col1[j] * col2[j];
		}
		df.load_column(col_names[i].c_str(), std::move(col));
	}

	return df;
}


std::vector<double> df_row_sum(const DataFrame& df) {
	
	int r = df.shape().first;
	int c = df.shape().second;
	std::vector<double> value(r, 0.0);

	for (int i = 0; i < c; i++)
	{
		auto& col = df.get_column<double>(i);
		for (int j = 0; j < r; j++)
		{
			value[j] += col[j];
		}
	}

	return value;

}


//vector 转 Matrix，列向量
Matrix vector_to_matrix(const std::vector<double>& vec) {
	int len = vec.size();
    Matrix mat(len, 1, 0.0);
    for (int i = 0; i < len; i++)
    {
          mat(i, 0) = vec[i];
    }
    return mat;
}


// 等权均值，列向量
Matrix eql_mean(const DataFrame& df,std::vector<std::string> col_names) {
	int n = df.shape().second;
	Matrix r(n, 1, 0.0);



	for (long i = 0; i < n; ++i) {
		hmdf::MeanVisitor<double> mv;
		mv.pre();
		df.single_act_visit<double>(col_names[i].c_str(), mv);
		mv.post();
		r(i, 0) = mv.get_result();
	}
	return r;
}


// ewm均值，列向量
Matrix ewm_mean(const DataFrame& df,const std::vector<std::string>& names,int span) {
	int n = names.size();
	Matrix r(n, 1, 0.0);

	for (int i = 0; i < n; ++i) {
		hmdf::ewm_v<double> v{
			hmdf::exponential_decay_spec::span,
			static_cast<double>(span),
			false
		};
		v.pre();
		df.single_act_visit<double>(names[i].c_str(), v);
		v.post();

		const auto& series = v.get_result();
		r(i, 0) = series.back();   // 只取最后一个值
	}
	return r;
}



// 转换为c_str数组
std::vector<const char*>to_c_names(const std::vector<std::string>& names) {
	std::vector<const char*> out;
	out.reserve(names.size());
	for (const auto& s : names) out.push_back(s.c_str());
	return out;
}



// 协方差矩阵，ewm
// 在DataFrame提供的方法中,不提供adjust和bias参数，强制为 adjust = True; 而python中使用的是adjust = False,bias = False(默认)；因此必须手写
double ewm_cov_adjust_false_last(const std::vector<double>& x,const std::vector<double>& y,int span) {
	if (x.size() < 2 || x.size() != y.size())
		return std::numeric_limits<double>::quiet_NaN();

	const double alpha = 2.0 / (span + 1.0);
	const double beta = 1.0 - alpha;

	double sx = x[0];
	double sy = y[0];
	double sxy = x[0] * y[0];
	double Q = 1.0;               
	double last = 0;

	for (std::size_t i = 1; i < x.size(); ++i) {
		sx = beta * sx + alpha * x[i];
		sy = beta * sy + alpha * y[i];
		sxy = beta * sxy + alpha * x[i] * y[i];
		Q = beta * beta * Q + alpha * alpha;


		last = (sxy - sx * sy) / (1.0 - Q);
	}
	return last;
}


Matrix ewm_cov(const DataFrame& df,const std::vector<std::string>& names,int span) {
	int n = names.size();
	Matrix cov(n, n, 0.0);

	for (int i = 0; i < n; ++i) {
		const auto& xi = df.get_column<double>(i);
		for (long j = i; j < n; ++j) {
			const auto& yj = df.get_column<double>(j);
			const double v = ewm_cov_adjust_false_last(xi, yj, span);
			cov(i, j) = cov(j, i) = v;   
		}
	}
	return cov;
}


// 从协方差矩阵中获得标准差向量，列向量
Matrix stdv_from_cov(const Matrix& cov) {
	int n = cov.rows();
	Matrix r(n, 1, 0.0);
	for (int i = 0; i < n; i++) {
		r(i, 0) = std::sqrt(cov(i, i));
	}
	return r;
}


// 获取目标函数需要的数据
DivOptData get_div_data(const DataFrame& df, bool ewm,const std::vector<std::string>& names,int window) {
	int n = names.size();
	Matrix stdev(n, 1, 0.0);
	Matrix cov;

	if (!ewm) {
		cov = df.covariance_matrix<double>(to_c_names(names));
		stdev = stdv_from_cov(cov);
	}
	else {
		cov = ewm_cov(df, names, window);
		stdev = stdv_from_cov(cov);
	}
	return DivOptData(stdev, cov);
}

MvoOptData get_mvo_data(const DataFrame& df, bool ewm,const std::vector<std::string>& names,int& window, int& risk_averse) {

	int n = names.size();
	Matrix cov;
	Matrix ret;

	if (!ewm) {
		cov = df.covariance_matrix<double>(to_c_names(names));
		ret = eql_mean(df, names);
	}
	else {
		cov = ewm_cov(df, names, window);
        ret = ewm_mean(df, names, window);
	}
	return MvoOptData(cov, ret, risk_averse);
}
