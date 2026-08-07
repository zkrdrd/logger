#include <httplib.h>
#include <nlohmann/json.hpp>
#include <thread>
#include <mutex>
#include <unordered_map>
#include <string>

struct Task {
    std::string status = "pending";
    nlohmann::json result;
};

std::mutex mtx;
std::unordered_map<std::string, std::shared_ptr<Task>> tasks;
int task_counter = 0;

void process_task(std::shared_ptr<Task> task, const std::string& data,
                  const std::string& callback_url) {
    // Имитация долгой работы
    std::this_thread::sleep_for(std::chrono::seconds(2));
    {
        std::lock_guard lock(mtx);
        task->status = "done";
        task->result = {{"processed", data}};
    }
    // Если передан callback – отправляем результат
    if (!callback_url.empty()) {
        httplib::Client cli("callback-host"); // URL парсить отдельно
        cli.Post(callback_url, task->result.dump(), "application/json");
    }
}

int main() {
    httplib::Server svr;

    svr.Post("/logger/send", [](const httplib::Request& req, httplib::Response& res) {
        auto body = nlohmann::json::parse(req.body);
        std::string data = body.value("data", "");
        std::string callback = body.value("callback_url", "");

        auto task = std::make_shared<Task>();
        int id;
        {
            std::lock_guard lock(mtx);
            id = ++task_counter;
            tasks[std::to_string(id)] = task;
        }

        std::thread(process_task, task, data, callback).detach();

        nlohmann::json resp = {
            {"task_id", id},
            {"status_url", "/compute/" + std::to_string(id)}
        };
        res.status = 202;
        res.set_content(resp.dump(), "application/json");
    });

    svr.Get(R"(/compute/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        std::string id = req.matches[1];
        std::shared_ptr<Task> task;
        {
            std::lock_guard lock(mtx);
            auto it = tasks.find(id);
            if (it == tasks.end()) {
                res.status = 404;
                return;
            }
            task = it->second;
        }
        nlohmann::json j = {{"status", task->status}};
        if (task->status == "done")
            j["result"] = task->result;
        res.set_content(j.dump(), "application/json");
    });

    svr.listen("0.0.0.0", 8080);
}