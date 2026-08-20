import React, { useState, useContext } from 'react';
import { useNavigate } from 'react-router-dom';
import { AuthContext } from '../context/AuthContext';
import { useToast } from '../components/Toast';

export default function Login() {
    const [userId, setUserId] = useState('');
    const [password, setPassword] = useState('');
    const { login } = useContext(AuthContext);
    const { addToast } = useToast();
    const navigate = useNavigate();

    const handleLogin = async (e) => {
        e.preventDefault();
        try {
            await login(userId, password);
            const role = localStorage.getItem('role');
            if (role === 'Student') navigate('/student');
            else if (role === 'Faculty') navigate('/faculty');
            else if (role === 'Admin') navigate('/admin');
            addToast('Login successful', 'success');
        } catch (err) {
            addToast(err.toString(), 'error');
        }
    };

    return (
        <div className="max-w-md mx-auto mt-20 bg-white p-8 border rounded shadow-sm">
            <h2 className="text-2xl font-bold mb-6 text-center">NexusEnroll Login</h2>
            <form onSubmit={handleLogin} className="space-y-4">
                <div>
                    <label className="block text-sm font-medium">User ID</label>
                    <input type="text" value={userId} onChange={e=>setUserId(e.target.value)} className="w-full border p-2 rounded mt-1" required />
                </div>
                <div>
                    <label className="block text-sm font-medium">Password</label>
                    <input type="password" value={password} onChange={e=>setPassword(e.target.value)} className="w-full border p-2 rounded mt-1" required />
                </div>
                <button type="submit" className="w-full bg-blue-600 text-white py-2 rounded hover:bg-blue-700">Sign In</button>
            </form>
            <p className="mt-4 text-xs text-gray-500 text-center">Supports Student, Faculty, and Admin accounts.</p>
        </div>
    );
}
