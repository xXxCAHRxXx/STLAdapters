#pragma once

#include <iostream> 
#include <filesystem>
#include <fstream>
#include <optional>
#include <type_traits>
#include <memory>
#include <string>
#include <utility>
#include <type_traits>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <functional>
#include <expected>

namespace fs = std::filesystem;

template<typename T>
concept ForwardRange = requires(T t) {
	t.begin();
	t.end();
	++t.begin();
	*t.begin();
	t.begin() == t.end();
	{ t.begin() } -> std::same_as<decltype(t.end())>;
};

template <typename F, typename T>
concept Functor = requires(T t, F f){
	f(*t.begin());
};

template <typename F, typename T>
concept FunctorFilter = requires(T t, F f){
	{ f(*t.begin()) } -> std::same_as<bool>;
} && Functor<F, T>;

template <typename T>
struct is_optional : std::false_type 
{};

template <typename T>
struct is_optional<std::optional<T>> : std::true_type 
{};

template <typename T>
constexpr bool is_optional_v = is_optional<T>::value;

template<typename T>
concept ForwardRangeAndNullOpt = requires(T t) {
	requires is_optional_v<typename T::const_iterator::value_type>;
} && ForwardRange<T>;

template<typename T>
concept ForwardRangeAndIStream = requires {
	std::derived_from<typename T::const_iterator::value_type, std::istream>;
} && ForwardRange<T>;

template <typename T>
struct is_expected : std::false_type 
{};

template <typename T, typename E>
struct is_expected<std::expected<T, E>> : std::true_type 
{};

template<typename T>
concept ForwardRangeAndExpected = requires(T t) {
	requires is_expected<typename T::const_iterator::value_type>::value;
} && ForwardRange<T>;

template <typename LeftRange, typename RightRange, typename LeftFunc, typename RightFunc>
concept JoinRequirements = 
ForwardRange<LeftRange> && 
ForwardRange<RightRange> &&
requires(const LeftRange& left_range, const LeftFunc& left_func) {
	{ left_func(*left_range.begin()) }; 
} &&
requires(const RightRange& right_range, const RightFunc& right_func) {
	{ right_func(*right_range.begin()) }; 
} &&
requires(const LeftRange& left_range, const LeftFunc& left_func, const RightRange& right_range, const RightFunc& right_func) {
	{ left_func(*left_range.begin()) == right_func(*right_range.begin()) } -> std::convertible_to<bool>;
} &&
requires(const RightRange& right_range, const RightFunc& right_func) {
	{ std::hash<decltype(right_func(*right_range.begin()))>{}(right_func(*right_range.begin())) }  -> std::convertible_to<std::size_t>;
};


template<typename Range, typename T, typename Aggregator, typename KeyFunc>
concept AggregateByKeyRequirements = 
ForwardRange<Range> &&
requires(KeyFunc key_func, const Range::const_iterator::value_type& range_obj) {
	key_func(range_obj);
} &&
requires(Aggregator aggregator, const Range::const_iterator::value_type& range_obj, T& t) {
	{ aggregator(range_obj, t) } -> std::same_as<void>; 
} &&
requires (decltype(std::declval<KeyFunc>()(std::declval<typename Range::const_iterator::value_type>())) key) {
	{ std::hash<decltype(key)>{}(key) } -> std::convertible_to<std::size_t>;
};

class Dir_iterator {
public:
	using value_type = fs::path;

	Dir_iterator() = default;
	Dir_iterator(const fs::path& path_, bool is_recursive)
	: it_(path_)
	, is_recursive_(is_recursive)
	{
		NextFile();
	}

	bool operator==(const Dir_iterator& other) const {
		return it_ == other.it_;
	}

	Dir_iterator operator++() {
		++it_;
		NextFile();

		return *this;
	}

	fs::path operator*() const {
		return *it_;
	}
private:
	void NextFile() {
		while (it_ != end_ && (*it_).is_directory()) {
			if (!is_recursive_)
				it_.disable_recursion_pending();
			++it_;
		}
	}

	fs::recursive_directory_iterator it_;
	fs::recursive_directory_iterator end_;
	bool is_recursive_;
};

class Dir {
public:
	using const_iterator = Dir_iterator;

	Dir(const fs::path& path, bool is_recursive)
	: path_(path)
	, is_recursive_(is_recursive)
	, begin_(path, is_recursive)
	{}

	const_iterator begin() const {
		return begin_;
	}
	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
	fs::path path_;
	bool is_recursive_;
};

template <typename Iterator>
class OpenFiles_iterator {
public:
	using value_type = std::ifstream&;

	OpenFiles_iterator(Iterator it, Iterator end)
	: it_(it)
	, end_(end) 
	{
		OpenNextFile();
	}

	bool operator==(const OpenFiles_iterator& other) const {
		return it_ == other.it_;
	}

	OpenFiles_iterator operator++() {
		++it_;
		OpenNextFile();
		return *this;
	}

	std::ifstream& operator*() const {
		return *stream_;
	}
private:
	void OpenNextFile() {
		while (it_ != end_) {
			stream_ = std::make_shared<std::ifstream>(*it_);
			if ((*stream_).is_open())
				return;
			++it_;
		}
	}

	Iterator it_;
	Iterator end_;
	std::shared_ptr<std::ifstream> stream_;
};

template <typename Range>
class OpenFiles_view {
public:
	using const_iterator = OpenFiles_iterator<typename Range::const_iterator>;

	OpenFiles_view(const Range& range) 
	: begin_(range.begin(), range.end())
	, end_(range.end(), range.end())
	{} 

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
};

class OpenFiles {};

template <typename Iterator>
class Split_iterator {
public:
	using value_type = std::string;

	Split_iterator(Iterator it, Iterator end, const std::string& delimiters)
	: it_(it)
	, end_(end)
	, delimiters_(delimiters)
	, ind_(0)
	{
		if (it_ != end) {
			const_cast<std::remove_cvref_t<decltype(*it_)>&>(*it_).seekg(0);
			std::istreambuf_iterator<char> begin((*it_).rdbuf()), end;
    		stream_.assign(begin, end);
			NextToken();
		}
	}

	bool operator==(const Split_iterator& other) const {
		return it_ == other.it_;
	}

	Split_iterator operator++() {
		NextToken();
		return *this;
	}

	std::string operator*() const {
		return token_;
	}
private:
	void NextToken() {
		if (stream_.size() <= ind_) {
			++it_;
			if (it_ == end_) {
				return;
			} else {
				ind_ = 0;
				std::istreambuf_iterator<char> begin((*it_).rdbuf()), end;
    			stream_.assign(begin, end);
			}
		}

		token_ = "";
		while (ind_ < stream_.size()) {
			if (std::find(delimiters_.begin(), delimiters_.end(), stream_[ind_]) != delimiters_.end()) {
				++ind_;
				break;
			}

			token_ += stream_[ind_];
			++ind_;
		}
	}

	Iterator it_;
	Iterator end_;
	std::string delimiters_;
	std::string token_;
	std::string stream_;
	size_t ind_;
};

template <typename Range>
class Split_view {
public:
	using const_iterator = Split_iterator<typename Range::const_iterator>;

	Split_view(const Range& range, const std::string& delimiters) 
	: begin_(range.begin(), range.end(), delimiters)
	, end_(range.end(), range.end(), delimiters)
	{}

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
};

class Split {
public:
	Split(const std::string& delimiters) 
	: delimiters_(delimiters)
	{}

	std::string GetDelimiters() const {
		return delimiters_;
	}
private:
	std::string delimiters_;
};

template<typename Range>
class AsDataFlow {
public:
	using const_iterator = Range::const_iterator;
	using value_type     = Range::value_type;

	AsDataFlow(const Range& range)
	: begin_(range.begin())
	, end_(range.end())
	{}

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
};

template <typename Stream, typename Delimeter>
class Write {
public:
	Write(Stream& stream, const Delimeter& delimeter)
	: stream_(stream)
	, delimeter_(delimeter)
	{}

	Stream& GetStream() const {
		return stream_;
	}

	Delimeter GetDelimeter() const {
		return delimeter_;
	}
private:
	Stream& stream_;
	Delimeter delimeter_;
}; 

template<typename Stream>
class Out {
public:
	Out(Stream& stream)
	: write_(stream, ' ')
	{}

	Write<Stream, char> GetWrite() const {
		return write_;
	}
private:
	Write<Stream, char> write_;
};


template<typename Iterator, typename Func>
class Transform_iterator {
public:
	using value_type = decltype(std::declval<Func>()(*std::declval<Iterator>()));

	Transform_iterator(Iterator it, const Func& func)
	: it_(it)
	, func_(func) 
	{}

	bool operator==(const Transform_iterator& other) const {
		return it_ == other.it_;
	}

	Transform_iterator operator++() {
		++it_;
		return *this;
	}

	auto operator*() const {
		return func_(*it_);
	}
private:
	Iterator it_;
	const Func& func_;
};

template<typename Range, typename Func>
class Transform_view {
public:
	using const_iterator = Transform_iterator<typename Range::const_iterator, Func>;

	Transform_view(const Range& range, const Func& func)
	: begin_(range.begin(), func)
	, end_(range.end(), func)
	{}

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
};

template<typename Func>
class Transform {
public:
	Transform(const Func& func)
	: func_(func) 
	{}

	const Func& GetFunc() const {
		return func_;
	}
private:
	const Func& func_;
};

template<typename Iterator, typename Func>
class Filter_iterator {
public:
	using value_type = Iterator::value_type;

	Filter_iterator(Iterator it, Iterator end, const Func& func)
	: it_(it)
	, end_(end)
	, func_(func) 
	{
		Next();
	}

	bool operator==(const Filter_iterator& other) const {
		return it_ == other.it_;
	}

	Filter_iterator operator++() {
		++it_;
		Next();
		
		return *this;
	}

	auto operator*() const {
		return *it_;
	}
private:
	void Next() {
		while (it_ != end_ && !func_(*it_)) 
			++it_;
	}
	Iterator it_;
	Iterator end_;
	const Func& func_;
};

template<typename Range, typename Func>
class Filter_view {
public:
	using const_iterator = Filter_iterator<typename Range::const_iterator, Func>;

	Filter_view(const Range& range, const Func& func)
	: begin_({ range.begin(), range.end(), func })
	, end_({ range.end(), range.end(), func })
	{}

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
};

template<typename Func>
class Filter {
public:
    Filter(const Func& func)
	: func_(func)
	{}

    const Func& GetFunc() const {
        return func_;
    }
private:
    const Func& func_;
};

template <typename Iterator>
class DropNullopt_iterator {
public:
	using value_type = Iterator::value_type;

	DropNullopt_iterator(Iterator it, Iterator end)
	: it_(it)
	, end_(end)
	{
		Next();
	}

	bool operator==(const DropNullopt_iterator& other) const {
		return it_ == other.it_;
	}

	DropNullopt_iterator operator++() {
		++it_;
		Next();
		
		return *this;
	}

	auto operator*() const {
		return *it_;
	}

private:
	void Next() {
		while (it_ != end_ && *it_ == std::nullopt) 
			++it_;
	}
	Iterator it_;
	Iterator end_;
};

template<typename Range>
class DropNullopt_view {
public:
	using const_iterator = DropNullopt_iterator<typename Range::const_iterator>;

	DropNullopt_view(const Range& range)
	: begin_({ range.begin(), range.end() })
	, end_({ range.end(), range.end() })
	{}

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
};

class DropNullopt 
{};

class AsVector 
{};

template <typename Range, typename T, typename Aggregator, typename KeyFunc>
class AggregateByKey_iterator {
	using KeyType   = decltype(std::declval<KeyFunc>()(std::declval<typename Range::const_iterator::value_type>()));
	using ValueType = std::remove_reference_t<T>;
public:
	using value_type = std::pair<KeyType, ValueType>;

	AggregateByKey_iterator(std::vector<KeyType>::const_iterator it,
		std::shared_ptr<std::unordered_map<KeyType, ValueType>> mp,
		std::shared_ptr<std::vector<KeyType>> vec)
	: it_(it)
	{
		mp_ = mp;
		vec_ = vec;
	}

	bool operator==(const AggregateByKey_iterator& other) const {
		return it_ == other.it_;
	}

	AggregateByKey_iterator operator++() {
		++it_;
		return *this;
	}

	auto operator*() const {
		return std::make_pair(*it_, (*mp_)[*it_]);
	}
private:
	std::shared_ptr<std::unordered_map<KeyType, ValueType>> mp_;
	std::shared_ptr<std::vector<KeyType>> vec_;
	std::vector<KeyType>::const_iterator it_;
};

template <typename Range, typename T, typename Aggregator, typename KeyFunc>
class AggregateByKey_view {
	using KeyType   = decltype(std::declval<KeyFunc>()(std::declval<typename Range::const_iterator::value_type>()));
	using ValueType = std::remove_reference_t<T>;
public:
	using const_iterator = AggregateByKey_iterator<Range, T, Aggregator, KeyFunc>;

	AggregateByKey_view(std::shared_ptr<std::unordered_map<KeyType, ValueType>> mp, std::shared_ptr<std::vector<KeyType>> vec)
	: end_(vec->end(), nullptr, nullptr)
	, begin_(vec->begin(), mp, vec)
	{}

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator end_;
	const_iterator begin_;
};

template <typename T, typename Aggregator, typename KeyFunc>
class AggregateByKey {
public:
	AggregateByKey(const T& start_value, const Aggregator& aggregator, const KeyFunc& key_func)
	: start_value_(start_value)
	, aggregator_(aggregator)
	, key_func_(key_func)
	{}

	T GetStartValue() const {
		return start_value_;
	}

	const Aggregator& GetAggregator() const {
		return aggregator_;
	}

	const KeyFunc& GetKeyFunc() const {
		return key_func_;
	}
private:
	T start_value_;
	const Aggregator& aggregator_;
	const KeyFunc& key_func_;
};

template <typename Iterator, bool WithError>
class SplitExpected_iterator {
public:
	using value_type = std::conditional_t<WithError, typename Iterator::value_type::error_type, typename Iterator::value_type::value_type>;

	SplitExpected_iterator(Iterator it, Iterator end) 
	: it_(it)
	, end_(end)
	{
		Next();
	}

	bool operator==(const SplitExpected_iterator& other) const {
		return it_ == other.it_;
	}

	SplitExpected_iterator operator++() {
		++it_;
		Next();
		return *this;
	}

	auto operator*() const {
		if constexpr (WithError) {
			return (*it_).error();
		} else {
			return *it_;
		}
	}
private:
	void Next() {
		if (WithError) {
			while (it_ != end_ && *it_)
				++it_;
		} else {
			while (it_ != end_ && !(*it_))
				++it_;
		}
	}
	Iterator it_; 
	Iterator end_; 
};


template <typename Range, bool WithError>
class SplitExpected_view {
public:
	using const_iterator = SplitExpected_iterator<typename Range::const_iterator, WithError>;

	SplitExpected_view(const Range& range)
	: begin_(range.begin(), range.end())
	, end_(range.end(), range.end())
	{}

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
};

class SplitExpected 
{};

template <typename Key, typename Value>
struct KV {
	using key_type   = Key;
	using value_type = Value;

	Key key;
	Value value;

	bool operator==(const KV& other) const = default;
};

template <typename Base, typename Joined>
struct JoinResult {
	Base base;
	std::optional<Joined> joined;

	bool operator==(const JoinResult& other) const = default;
};

template <typename>
struct is_kv : std::false_type {};

template <typename T, typename U>
struct is_kv<KV<T, U>> : std::true_type {};

template <typename T>
constexpr bool is_kv_v = is_kv<T>::value;

template <typename Iterator, typename LeftRange, typename RightRange, typename LeftFunc, typename RightFunc, bool IsKV>
class Join_iterator {
	using KeyRightFunc   = decltype(std::declval<RightFunc>()(std::declval<typename RightRange::const_iterator::value_type>()));
	using ValRightFunc   = typename RightRange::const_iterator::value_type;
	using LeftValueType  = typename LeftRange::const_iterator::value_type;
    using RightValueType = typename RightRange::const_iterator::value_type;

public:
	using value_type = JoinResult<LeftValueType, RightValueType>;

	Join_iterator(Iterator it, std::unique_ptr<std::unordered_map<KeyRightFunc, ValRightFunc>> mp, const LeftFunc& left_func)
	: it_(it)
	, right_mp_(std::move(mp))
	, left_func_(left_func)
	{}

	bool operator==(const Join_iterator& other) const {
		return it_ == other.it_;
	}

	Join_iterator operator++() {
		++it_;
		return *this;
	}

	auto operator*() const {
		value_type res;
		res.base = *it_;
		if (right_mp_->find(left_func_(*it_)) == right_mp_->end()) {
			res.joined = std::nullopt;
		} else {
			res.joined = (*right_mp_)[left_func_(*it_)];
		}
		return res;
	}
private:
	Iterator it_;
	std::shared_ptr<std::unordered_map<KeyRightFunc, ValRightFunc>> right_mp_;
	const LeftFunc& left_func_;
};

template <typename Iterator, typename LeftRange, typename RightRange, typename LeftFunc, typename RightFunc>
class Join_iterator<Iterator, LeftRange, RightRange, LeftFunc, RightFunc, true> {
	using KeyRightFunc   = decltype(std::declval<RightFunc>()(std::declval<typename RightRange::const_iterator::value_type>()));
	using ValRightFunc   = typename RightRange::const_iterator::value_type;
	using LeftValueType  = typename LeftRange::const_iterator::value_type;
    using RightValueType = typename RightRange::const_iterator::value_type;

public:
	using value_type = JoinResult<typename LeftValueType::value_type, typename RightValueType::value_type>;

	Join_iterator(Iterator it, std::unique_ptr<std::unordered_map<KeyRightFunc, ValRightFunc>> mp, const LeftFunc& left_func)
	: it_(it)
	, right_mp_(std::move(mp))
	, left_func_(left_func)
	{}

	bool operator==(const Join_iterator& other) const {
		return it_ == other.it_;
	}

	Join_iterator operator++() {
		++it_;
		return *this;
	}

	auto operator*() const {
		value_type res;
		res.base = (*it_).value;
		if (right_mp_->find(left_func_(*it_)) == right_mp_->end()) {
			res.joined = std::nullopt;
		} else {
			res.joined = (*right_mp_)[left_func_(*it_)].value;
		}
		return res;
	}
private:
	Iterator it_;
	std::shared_ptr<std::unordered_map<KeyRightFunc, ValRightFunc>> right_mp_;
	const LeftFunc& left_func_;
};


template <typename LeftRange, typename RightRange, typename LeftFunc, typename RightFunc>
class Join_view {
	using KeyRightFunc = decltype(std::declval<RightFunc>()(std::declval<typename RightRange::const_iterator::value_type>()));
	using ValRightFunc = typename RightRange::const_iterator::value_type;
public:
	using const_iterator = Join_iterator<typename LeftRange::const_iterator, LeftRange, RightRange, LeftFunc, RightFunc, is_kv_v<typename LeftRange::const_iterator::value_type>>;

	Join_view(const LeftRange& left_range, std::unique_ptr<std::unordered_map<KeyRightFunc, ValRightFunc>> mp, const LeftFunc& left_func_)
	: begin_(left_range.begin(), std::move(mp), left_func_)
	, end_(left_range.end(), nullptr, left_func_)
	{}

	const_iterator begin() const {
		return begin_;
	}

	const_iterator end() const {
		return end_;
	}
private:
	const_iterator begin_;
	const_iterator end_;
};

static auto left_function = [](const auto& kv) { return kv.key; };
static auto right_function = [](const auto& kv) { return kv.key; };

template <typename RightRange,
    	  typename LeftFunc = decltype(left_function),
          typename RightFunc = decltype(right_function)>
class Join {
public:
	Join(const RightRange& right_range)
		: right_range_(right_range)
		, left_func_(left_function)
		, right_func_(right_function)
	{}

	Join(const RightRange& right_range, const LeftFunc& left_func, const RightFunc& right_func)
		: right_range_(right_range)
		, left_func_(left_func)
		, right_func_(right_func)
	{}

	RightRange GetRightRange() const {
		return right_range_;
	}

	const LeftFunc& GetLeftFunc() const {
		return left_func_;
	}

	const RightFunc& GetRightFunc() const {
		return right_func_;
	}
private:
	RightRange right_range_;
	const LeftFunc& left_func_;
	const RightFunc& right_func_;
};

template <ForwardRange Range, Functor<Range> Func>
Transform_view<Range, Func> operator|(const Range& range, const Transform<Func>& func) {
	return { range, func.GetFunc() };
}

template <ForwardRange Range, FunctorFilter<Range> Func>
Filter_view<Range, Func> operator|(const Range& range, const Filter<Func>& filter) {
	return { range, filter.GetFunc() };
}

template <ForwardRangeAndNullOpt Range>
DropNullopt_view<Range> operator|(const Range& range, const DropNullopt&) {
	return { range };
}

template <ForwardRangeAndIStream Range>
Split_view<Range> operator|(const Range& range, const Split& split) {
	return { range, split.GetDelimiters()};
}

template <ForwardRange Range, typename Stream, typename Delimeter>
Range operator|(const Range& range, const Write<Stream, Delimeter>& write) {
	auto& stream   = write.GetStream();
	Delimeter del  = write.GetDelimeter();
	for (auto i : range) 
		stream << i << del;

	return range;
}

template <ForwardRange Range, typename Stream>
Range operator|(const Range& range, const Out<Stream>& out) {
	return range | out.GetWrite();
}

template <ForwardRange Range>
decltype(auto) operator|(const Range& range, const AsVector&) {
	std::vector<std::remove_cvref_t<decltype(*range.begin())>> res;
	for (const auto& i : range)
		res.push_back(i);

	return res;
}

template <typename Range, typename T, typename Aggregator, typename KeyFunc>
requires AggregateByKeyRequirements<Range, T, Aggregator, KeyFunc>
AggregateByKey_view<Range, T, Aggregator, KeyFunc> operator|(const Range& range, const AggregateByKey<T, Aggregator, KeyFunc>& aggregate_by_key) {
	using KeyType   = decltype(std::declval<KeyFunc>()(std::declval<typename Range::const_iterator::value_type>()));
	using ValueType = typename std::remove_reference_t<T>;
    auto mp = std::make_unique<std::unordered_map<KeyType, ValueType>>();
    auto vec = std::make_unique<std::vector<KeyType>>();
	for (const auto& i : range) {
		auto temp = aggregate_by_key.GetKeyFunc()(i);
		if (mp->find(temp) == mp->end()) {
			vec->push_back(temp);
			(*mp)[temp] = aggregate_by_key.GetStartValue();
		}
		aggregate_by_key.GetAggregator()(i, (*mp)[temp]);
	}
	return { std::move(mp), std::move(vec) };
}

template <ForwardRangeAndExpected Range>
decltype(auto) operator|(const Range& range, const SplitExpected& ) {
	return std::make_pair( SplitExpected_view<Range, true>(range), SplitExpected_view<Range, false>(range));
}

template <typename Range>
OpenFiles_view<Range> operator|(const Range& range, const OpenFiles& ) {
	return { range };
}

template <typename LeftRange, typename RightRange, typename LeftFunc, typename RightFunc>
requires JoinRequirements<LeftRange, RightRange, LeftFunc, RightFunc>
Join_view<LeftRange, RightRange, LeftFunc, RightFunc> operator|(const LeftRange& left_range, const Join<RightRange, LeftFunc, RightFunc>& join) {
	using KeyRightFunc = decltype(std::declval<RightFunc>()(std::declval<typename RightRange::const_iterator::value_type>()));
	using ValRightFunc = typename RightRange::const_iterator::value_type;

	auto right_mp = std::make_unique<std::unordered_map<KeyRightFunc, ValRightFunc>>();
	const RightFunc& right_func = join.GetRightFunc();
	for (const auto& i : join.GetRightRange()) {
		(*right_mp)[right_func(i)] = i;
	}
	return { left_range, std::move(right_mp), join.GetLeftFunc() };
}