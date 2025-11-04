#include <iostream>
#include <memory>
#include <sstream>
#include <vector>

#include <arrow/api.h>
#include <arrow/io/api.h>
#include <arrow/ipc/api.h>
#include <arrow/pretty_print.h>
#include <json/json.h>

int main() {
    const std::string raw = R"({"name":"Alice","age":30,"items":["apple","banana"]})";

    // 解析 JSON 字符串
    Json::CharReaderBuilder rbuilder;
    std::string errs;
    std::istringstream s(raw);
    Json::Value root;
    if (!Json::parseFromStream(rbuilder, s, &root, &errs)) {
        std::cerr << "JSON parse error: " << errs << std::endl;
        return 1;
    }

    // 读取字段并修改
    std::string name = root.get("name", "unknown").asString();
    int age = root.get("age", 0).asInt();
    std::cout << "Parsed: name=" << name << ", age=" << age << std::endl;
    root["age"] = age + 1;
    root["city"] = "Beijing";

    // 序列化并打印
    Json::StreamWriterBuilder wbuilder;
    wbuilder["indentation"] = "  ";
    std::cout << "Serialized JSON:\n" << Json::writeString(wbuilder, root) << std::endl;

    // 构建 Arrow 列数据
    arrow::StringBuilder name_builder;
    arrow::Int64Builder age_builder;

    if (!name_builder.Append("Alice").ok() || !age_builder.Append(30).ok() ||
        !name_builder.Append("Bob").ok() || !age_builder.Append(25).ok()) {
        std::cerr << "Append failed" << std::endl;
        return 1;
    }

    std::shared_ptr<arrow::Array> names;
    std::shared_ptr<arrow::Array> ages;
    auto res = name_builder.Finish(&names);
    if (!res.ok()) { std::cerr << res.ToString() << std::endl; return 1; }
    res = age_builder.Finish(&ages);
    if (!res.ok()) { std::cerr << res.ToString() << std::endl; return 1; }

    auto schema = arrow::schema({
        arrow::field("name", arrow::utf8()),
        arrow::field("age", arrow::int64())
    });

    auto batch = arrow::RecordBatch::Make(schema, names->length(), {names, ages});

    // 写入 Arrow IPC 文件（Result API）
    const std::string filename = "example.arrow";
    auto outfile_res = arrow::io::FileOutputStream::Open(filename);
    if (!outfile_res.ok()) { std::cerr << "Open output: " << outfile_res.status().ToString() << std::endl; return 1; }
    std::shared_ptr<arrow::io::FileOutputStream> outfile = *outfile_res;

    auto writer_res = arrow::ipc::MakeFileWriter(outfile.get(), schema);
    if (!writer_res.ok()) { std::cerr << "MakeFileWriter: " << writer_res.status().ToString() << std::endl; return 1; }
    std::shared_ptr<arrow::ipc::RecordBatchWriter> writer = *writer_res;

    res = writer->WriteRecordBatch(*batch);
    if (!res.ok()) { std::cerr << "WriteRecordBatch: " << res.ToString() << std::endl; return 1; }
    res = writer->Close();
    if (!res.ok()) { std::cerr << "Writer close: " << res.ToString() << std::endl; return 1; }
    res = outfile->Close();
    if (!res.ok()) { std::cerr << "Output close: " << res.ToString() << std::endl; return 1; }

    std::cout << "Wrote " << filename << std::endl;

    // 读取 Arrow IPC 文件并打印（Result API）
    auto infile_res = arrow::io::ReadableFile::Open(filename);
    if (!infile_res.ok()) { std::cerr << "Open input: " << infile_res.status().ToString() << std::endl; return 1; }
    std::shared_ptr<arrow::io::ReadableFile> infile = *infile_res;

    auto reader_res = arrow::ipc::RecordBatchFileReader::Open(infile.get());
    if (!reader_res.ok()) { std::cerr << "Open reader: " << reader_res.status().ToString() << std::endl; return 1; }
    std::shared_ptr<arrow::ipc::RecordBatchFileReader> reader = *reader_res;

    // 正确使用 ReadRecordBatch 返回 Result
    auto rb_res = reader->ReadRecordBatch(0);
    if (!rb_res.ok()) { std::cerr << "ReadRecordBatch: " << rb_res.status().ToString() << std::endl; return 1; }
    std::shared_ptr<arrow::RecordBatch> rb = *rb_res;

    auto table_result = arrow::Table::FromRecordBatches({rb});
    if (!table_result.ok()) { std::cerr << "Table from batches: " << table_result.status().ToString() << std::endl; return 1; }
    std::shared_ptr<arrow::Table> table = *table_result;

    arrow::PrettyPrintOptions options{/*indent=*/2};
    res = arrow::PrettyPrint(*table, options, &std::cout);
    if (!res.ok()) { std::cerr << "PrettyPrint: " << res.ToString() << std::endl; return 1; }

    return 0;
}